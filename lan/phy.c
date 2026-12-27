/* IP5100U on NPA201E rev 0C. The board management bus is PI10/PI11.
 * The recovery firmware uses PHY address 3 for the Port F MII. */
#include "port.h"
#define REG(a) (*(volatile uint32_t *)(a))
#define MPT REG(0x01000100u)
#define IO(reg) REG(0x02008000u+(reg))
enum { MDIO=1<<10, MDC=1<<11, PHY=3 };
extern void start_port(void);

void heartbeat(void){
    /* Keep an already running watchdog at its loader interval (60 s).
     * Leave the loader's watchdog configuration intact. */
    if(REG(0x01000110u)!=0x4d3c2b1au){
        mmio_write32(&REG(0x01000108u),0xa1b2c3d4u);
        REG(0x0100010cu)=MPT+720000000u;
        REG(0x01000108u)=0;
    }
}
uint32_t clock_ms(void){
    /* 12 MHz crystal timer. Unsigned subtraction also covers MPT wrap. */
    static uint32_t ticks,ms;
    uint32_t delta=MPT-ticks;
    if(delta>=12000){
        uint32_t n=delta/12000;
        ms+=n;
        ticks+=n*12000;
    }
    return ms;
}
static void wait_half(void){
    uint32_t t=MPT;
    while(MPT-t<5) {}
}
static void write_bits(unsigned value,unsigned count){
    while(count){
        --count;
        IO(8)&=~MDC;
        if(value & (1u<<count)) IO(8)|=MDIO;
        else IO(8)&=~MDIO;
        wait_half();
        IO(8)|=MDC;
        wait_half();
    }
}
static void preamble(void){
    IO(8)|=MDIO|MDC;
    IO(4)|=MDIO|MDC;
    write_bits(~0u,32);
}
static uint16_t phy_read(unsigned reg){
    unsigned v=0;
    preamble();
    write_bits((6u<<10)|(PHY<<5)|reg,14);
    IO(4)&=~MDIO;
    for(unsigned i=0;i<18;i++){
        IO(8)&=~MDC;
        wait_half();
        v=(v<<1)|!!(IO(12)&MDIO);
        IO(8)|=MDC;
        wait_half();
    }
    return v;
}
static void autonegotiate(void){
    preamble();
    write_bits((5u<<28)|(PHY<<23)|(2u<<16)|0x3300,32);
    IO(4)&=~MDIO;
}
void eth_start(void){
    IO(80)|=MDIO|MDC;
    IO(8)|=MDIO|MDC;
    IO(4)|=MDC;
    start_port();
}
void eth_update(void){
    static unsigned absent,negotiated;
    /* BMSR link bit latches low until read. Treat unplugging as a link
     * down event. Renew from scratch on the next active link. */
    phy_read(1);
    unsigned bmsr=phy_read(1);
    if(bmsr==0xffff || !bmsr){
        /* Some revisions do not expose MDIO at this address. Allow DHCP
         * retry in 100/full mode there instead of inventing an address. */
        if(absent<6) ++absent;
        if(absent==6) eth.mode=3;
        return;
    }
    absent=0;
    if(!negotiated){
        unsigned ctl=phy_read(0);
        if(ctl&0x8000) return;
        if((ctl&0x1c00)!=0x1000) autonegotiate();
        negotiated=1;
    }
    if(!(bmsr&4)){eth.mode=0;return;}
    unsigned common=phy_read(4)&phy_read(5);
    eth.mode=(common&0x100)?3:(common&0x80)?2:(common&0x40)?5:4;
}
