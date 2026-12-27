/* Port F, function 1, MII. IP51xx sections 5.11, 7.6, 7.12.1.
 * Thread 1 continuously services both FIFOs, independent of lwIP and the
 * game. The two hardware RX FIFOs contain just 32 words each. */
#include "port.h"
#define R(off) (*(volatile uint32_t *)(0x02005000u+(off)))
#define B(off) (*(volatile uint32_t *)(0x02005800u+(off)))
#define TIME (*(volatile uint32_t *)0x01000100u)
#define RX_RESET (1u<<30)
#define TX_RESET (1u<<31)
#define TX_START (1u<<16)
#define OWNER ((33u<<16)|(1u<<8))
#define STATUS R(16)
#define SET R(24)
#define CLEAR R(28)
#define TX R(32)
#define RX R(40)
#define LEVEL R(76)
#define RX_ERROR ((1u<<30)|(1u<<29)|(1u<<20)|(1u<<19))
#define FENCE() __asm__ volatile("":::"memory")
struct port eth __attribute__((section(".buffers"),aligned(32)));

static __attribute__((section(".port"))) void configure(unsigned mode){
    R(20)=0;
    mmio_write32(&R(0),OWNER|0xf1);
    __asm__ volatile("jmpt.t 1f\n1:":::"memory");
    R(48)=(mode&4)?9:5;
    mmio_write32(&R(0),OWNER|9);
    __asm__ volatile("jmpt.t 1f\n1:":::"memory");
    mmio_write32(&R(72),(8u<<16)|17);
    /* MAC config 1 bit 30 is reserved and must be zero (table 7-22). */
    mmio_write32(&B(0),0x800f0030);
    mmio_write32(&B(56),0x82808081);
    mmio_write32(&B(4),0x7104|(mode&1));
    mmio_write32(&B(8),0x40609060);
    mmio_write32(&B(16),1536);
    mmio_write32(&B(32),0x80000007);
    mmio_write32(&B(64),((uint32_t)et_mac[0]<<24)|(et_mac[1]<<16)|(et_mac[2]<<8)|et_mac[3]);
    mmio_write32(&B(68),((uint32_t)et_mac[4]<<24)|(et_mac[5]<<16));
    R(4)|=47;
    SET=RX_RESET;
    mmio_write32(&R(0),OWNER|1);
    SET=TX_RESET;
    SET=RX_RESET;
    CLEAR=~0u;
    mmio_write32(&R(20),0x5023);
    mmio_write32(&B(0),0x35);
    mmio_write32(&B(56),0x02000081);
    (void)B(0); /* Drain posted configuration before publishing eth.active. */
}

static inline __attribute__((always_inline)) void send8(const uint32_t *p){
    TX=p[0]; TX=p[1]; TX=p[2]; TX=p[3];
    TX=p[4]; TX=p[5]; TX=p[6]; TX=p[7];
}
static inline __attribute__((always_inline)) void take8(uint32_t *p){
    p[0]=RX; p[1]=RX; p[2]=RX; p[3]=RX;
    p[4]=RX; p[5]=RX; p[6]=RX; p[7]=RX;
}

__attribute__((noreturn,section(".port")))
void port_main(void){
    unsigned ri=0,ti=0;
    for(;;){
        unsigned mode=eth.mode;
        eth.active=0;
        while(!mode) mode=eth.mode;
        configure(mode);
        unsigned got=0,offset=0,words=0,fail=0;
        uint32_t t0=0,rt=0;
        struct packet *rx=&eth.rx[ri], *tx=&eth.tx[ti];
        eth.active=mode;
        while(eth.mode==mode){
            unsigned status=STATUS;
            unsigned level=LEVEL&0xffff;
            if(level || (status&2)){
                if(!got) rt=TIME;
                if((status&(1<<13)) || level>32 || got+level>ET_PACKET/4 || rx->size){
                    SET=RX_RESET;
                    fail=1;
                }else if(level>=16){
                    take8(rx->data+got);
                    take8(rx->data+got+8);
                    got+=16;
                }else if(status&2){
                    while(level--) rx->data[got++]=RX;
                    unsigned stat=R(68), n=stat&0xffff;
                    if(!fail && (stat&(1u<<23)) && !(stat&RX_ERROR)
                         && n>=60 && n<=1518 && got*4>=n-4){
                        /* RX byte count may include FCS. IPv4 also bounds
                         * the payload to its own total length. */
                        if(n>got*4) n=got*4;
                        if(n>1514) n=1514;
                        FENCE();
                        rx->size=n;
                        ri=(ri+1)%RX_COUNT;
                        rx=&eth.rx[ri];
                        ++eth.rx_count;
                    }else ++eth.drops;
                    got=fail=0;
                    CLEAR=0x3007;
                    R(0)^=8;
                }
                if(fail && (status&2)){
                    got=fail=0;
                    CLEAR=0x3007;
                    R(0)^=8;
                    ++eth.drops;
                }
            }else if((got || fail) && TIME-rt>48000){
                SET=RX_RESET;
                CLEAR=0x3007;
                R(0)=(R(0)&~8u)|((R(64)&2)<<2);
                got=fail=0;
                ++eth.drops;
            }
            if(offset==1){
                /* The ready indication can drop during a TX FIFO reset.
                 * Keep servicing RX until the channel can accept data. */
                if(R(64)&1){
                    send8(tx->data);
                    send8(tx->data+8);
                    CLEAR=0xc038;
                    SET=TX_START;
                    t0=TIME;
                    offset=16;
                }else if(TIME-t0>60000){
                    ++eth.underruns;
                    tx->size=0;
                    ti=(ti+1)%TX_COUNT;
                    tx=&eth.tx[ti];
                    offset=0;
                }
            }else if(offset){
                /* One 8-word refill fits at the half-full watermark.
                 * Never read past the fixed, word-padded packet buffer. */
                if((status&0x30) || (status&0x8000) || TIME-t0>60000){
                    if(!(status&32) || (R(60)&(1u<<26))) ++eth.underruns;
                    else ++eth.tx_count;
                    FENCE();
                    tx->size=0;
                    ti=(ti+1)%TX_COUNT;
                    tx=&eth.tx[ti];
                    offset=0;
                }else if(offset<words && (LEVEL>>16)<=8){
                    send8(tx->data+offset);
                    offset+=8;
                }
            }else if(tx->size){
                unsigned bytes=tx->size;
                FENCE();
                SET=TX_RESET;
                R(52)=bytes;
                words=(bytes+3)>>2;
                t0=TIME;
                offset=1;
            }
        }
        /* Drop queued packets belonging to a previous link. Preserve queue
         * positions so the producer can continue after a new lease. */
        eth.active=0;
        mmio_write32(&B(0),0);
        /* IP51xx 5.18.3 requires a read to flush posted writes before
         * the next function reset, even if the speed changed in place. */
        (void)B(0);
        while(eth.tx[ti].size){
            eth.tx[ti].size=0;
            ti=(ti+1)%TX_COUNT;
        }
    }
}
