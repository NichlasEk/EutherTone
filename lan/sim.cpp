/* CPU integration test. The mock cable only connects to stdin/stdout.
 * No host interface, raw sockets or broadcasts on the development LAN. */
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <deque>
#include <array>
#include <algorithm>
#include <string>
#include "boot.h"
using Bytes=std::vector<unsigned char>;
static uint64_t ticks,extra;
static uint32_t be(const unsigned char *p){
    return uint32_t(p[0])<<24|p[1]<<16|p[2]<<8|p[3];
}
static void put(unsigned char *p,uint32_t x){
    p[0]=x>>24;p[1]=x>>16;p[2]=x>>8;p[3]=x;
}
struct Wire{
    unsigned char gm[4096]={},pi[128]={},timer[64]={};
    unsigned char spi[128]={},ocm[12]={},pll[128]={},pattern[8]={};
    unsigned char ddr[0x1100]={};
    unsigned id_reads=0,bist=0,wakes=0,patterns=0;
    bool alarm=false,training=false;
    unsigned serial=0, bits=0, response=0, bit=0, reads=0;
    unsigned speed=100, received=0, sent=0, resync=0;
    unsigned delay=31;
    std::deque<Bytes> incoming,outgoing;
    Bytes fill;
    uint64_t tx_begin=0,rx_begin=0,ready=0;
    unsigned tx_total=0,rx_offset=0;
    bool link=true,armed=false,ended=false,posted=false;
    bool idle() const;
    void mdio(unsigned prev,unsigned now){
        if(!((prev^now)&2048) || (now&2048)) return;
        if(be(pi+4)&1024) return;
        if(bit) --bit;
        put(pi+12,((response>>bit)&1)<<10);
    }
    void rise(unsigned prev,unsigned now){
        if(!((prev^now)&2048) || !(now&2048) || !(be(pi+4)&1024)) return;
        serial=(serial<<1)|!!(now&1024);
        ++bits;
    }
    void direction(unsigned prev,unsigned now){
        if(!(prev&1024) || (now&1024)) return;
        if(bits==46){
            assert((serial>>10&15)==6 && (serial>>5&31)==3);
            ++reads;
            switch(serial&31){
                case 0:response=0x3100;break;
                case 1:response=link?0x782d:0x7809;break;
                case 4:response=0x01e1;break;
                case 5:response=speed==100?0x01e1:0x0041;break;
                default:abort();
            }
            bit=18;
        }else assert(bits==64);
        bits=serial=0;
    }
    void advance(){
        if(tx_begin){
            unsigned passed=(ticks-tx_begin)/delay;
            unsigned n=std::min(passed,(tx_total+3)/4);
            unsigned need=std::min(n*4,tx_total);
            if(need>fill.size()){
                put(gm+16,be(gm+16)|0x8010);
                tx_begin=0;
            }else if(need==tx_total){
                outgoing.emplace_back(fill.begin(),fill.begin()+tx_total);
                ++sent;
                put(gm+16,be(gm+16)|32);
                put(gm+60,0x00100000|tx_total);
                tx_begin=0;
                fill.clear();
            }
        }
        unsigned tx_level=fill.size()/4-(tx_begin?(ticks-tx_begin)/delay:0);
        unsigned level=0;
        if(!incoming.empty() && (be(gm+0x800)&4)){
            if(!rx_begin) rx_begin=ticks;
            unsigned n=incoming.front().size();
            unsigned words=std::min(unsigned((ticks-rx_begin)/delay),(n+3)/4);
            if(words>rx_offset) level=words-rx_offset;
            unsigned flags=be(gm+16);
            if(words>0) flags|=4;
            if(words>=16) flags|=1;
            if(level>32){flags|=0x2000;level=32;}
            if(level>=17) flags|=4096;
            if(!ended && words==(n+3)/4){
                ended=true;
                flags|=2;
                put(gm+68,(1<<23)|n);
            }
            put(gm+16,flags);
        }
        put(gm+76,tx_level<<16|level);
        put(gm+64,tx_level<<16|(ticks>=ready)|((be(gm)&8)>>2));
    }
    unsigned char *address(uint32_t a){
        if(a-0x01000000u<sizeof pll) return pll+(a-0x01000000u);
        if(a-0x01000200u<sizeof pattern) return pattern+(a-0x01000200u);
        if(a-0x02006000u<sizeof ddr) return ddr+(a-0x02006000u);
        if(a-0x01000700u<sizeof ocm) return ocm+(a-0x01000700u);
        if(a-0x02000000u<sizeof spi) return spi+(a-0x02000000u);
        if(a-0x01000100u<sizeof timer) return timer+(a-0x01000100u);
        if(a-0x02005000u<sizeof gm) return gm+(a-0x02005000u);
        if(a-0x02008000u<sizeof pi) return pi+(a-0x02008000u);
        return nullptr;
    }
    bool write(uint32_t a,unsigned char x){
        auto p=address(a);
        if(!p) return false;
        /* Latch complete big-endian MMIO writes. */
        static unsigned prev;
        if(!(a&3)) prev=be(p);
        *p=x;
        if((a&3)!=3) return true;
        unsigned data=be(p-3);
        if(a==0x01000107) alarm=true;
        if(a==0x01000707 && (data&0x88)==0x88) {
            /* OCM test first deasserts done, then asserts it. */
            put(ocm+8,++bist>=2?8:0);
        }
        if(a==0x02006807 && (data&0x01000000)){
            /* Controller ready. Use synthetic timing windows below. */
            put(ddr+0x800,12<<16);
            training=true;
        }
        if(a==0x0200001f) put(spi+16,be(spi+16)&~data);
        if(a==0x0200001b && (data&0x10000)){
            /* During normal init the stock loader identifies this M25P32
             * via RDID. The model accepts no programming operations. */
            assert(be(spi+52)==0x80000030 && be(spi+56)==0x9f000000);
            ++id_reads;
            put(spi+64,0x202016);
            put(spi+16,1);
        }
        if(a==0x0200800b){mdio(prev,data);rise(prev,data);}
        if(a==0x02008007) direction(prev,data);
        if(a-0x02005000<sizeof gm){
            // IP51xx section 5.18.3. On a slow bus a posted register
            // write may still be pending at the next function reset.
            if(a>=0x02005800) posted=true;
            switch((a-0x02005000)&~3){
            case 0:
                if(data & 0x10) assert(!posted);
                if(armed && ((prev^data)&8) && rx_begin){
                    ++received;
                    incoming.pop_front();rx_begin=rx_offset=0;ended=false;
                }
                break;
            case 24:
                if(data&(1u<<31)){fill.clear();tx_begin=0;ready=ticks+96;}
                if(data&(1u<<30)) ++resync;
                if(data&(1u<<16)){
                    assert(be(gm+0x800)&1);
                    assert((be(gm)&0x3f1f07)==0x210101);
                    assert(be(gm+48)==(speed==100?5:9));
                    assert(be(gm+0x804)==0x7105);
                    assert(be(gm+0x840)==0x02455451 && be(gm+0x844)==0x000c0000);
                    tx_total=be(gm+52);
                    assert(tx_total>=60 && tx_total<=1514);
                    tx_begin=ticks;
                }
                break;
            case 28:put(gm+16,be(gm+16)&~data);break;
            case 32:
                assert(ticks>=ready);
                fill.insert(fill.end(),p-3,p+1);
                assert(fill.size()<=1536);
                break;
            case 0x800:armed=(data&5)==5;break;
            }
        }
        return true;
    }
    bool read(uint32_t a,unsigned char& x){
        if(training && a-0x40000420u<4){
            /* The actual calibration searches until it sees a bad read
             * on both edges. An ideal RAM which never fails hangs here.
             * These tap ranges are test inputs, not hardware measurements. */
            unsigned write=(be(ddr+0x800+76)>>16)&127;
            unsigned read=(be(ddr+0x800+52)>>16)&127;
            unsigned lane=(be(ddr+0x800+52)>>((a&1)?0:8))&127;
            if(write<35 || write>67 || read<67 || read>99 || lane<5 || lane>33){
                x=~pattern[4+(a&3)];
                return true;
            }
        }
        auto p=address(a);
        if(!p) return false;
        if(a==0x01000204) put(p,0x33112200u+(++patterns)*0x1020305u);
        if(a==0x01000100 || a==0x01000114) put(p,uint32_t(extra+ticks/8));
        if(a-0x02005000<sizeof gm && !(a&3)){
            if(a>=0x02005800) posted=false;
            advance();
            if(a==0x02005028){
                assert(!incoming.empty() && rx_offset*4<incoming.front().size());
                auto& b=incoming.front();
                memset(p,0,4);
                memcpy(p,b.data()+rx_offset*4,std::min(size_t(4),b.size()-rx_offset*4));
                ++rx_offset;
            }
        }
        x=*p;
        return true;
    }
};
static Wire wire;
static bool lab_read(uint32_t a,unsigned char& v){return wire.read(a,v);}
static bool lab_write(uint32_t a,unsigned char v){return wire.write(a,v);}
#define LAN_LAB
#define BOARD_LAB
#include "../net/model.hpp"

static unsigned char *ring(){return ram.sram+0x10000;}
static void load(const char *file,unsigned char *dst,size_t n){
    std::ifstream f(file,std::ios::binary|std::ios::ate);
    assert(f.good() && (size_t)f.tellg()==n);
    f.seekg(0); f.read((char*)dst,n); assert((size_t)f.gcount()==n);
}
struct LabCpu : Cpu {
    void check_access(){
        // SID can round down unaligned operations instead of stopping.
        // A rounded operation can mask an error that traps on IP51xx.
        unsigned cause=get_h_dcapt_thread();
        if(cause & (DCAPT_MISALIGNED_SRC | DCAPT_MISALIGNED_DEST |
                    DCAPT_ILLEGAL_SRC | DCAPT_ILLEGAL_DEST)){
            fprintf(stderr,"SID data access error at %08x, status %08x\n",
                    get_h_dcapt_pc(),cause);
            abort();
        }
    }
    void check_threads(){
        assert((get_h_mt_enable()&3)==3 && (get_h_mt_priority()&3)==3);
        assert(!(get_h_mt_schedule()&3));
    }
};
struct Lab{
    LabCpu cpu;
    sid::component& comp=cpu;
    sid::pin *exec,*sched;
    uint32_t main_pc=0,port_pc=0;
    unsigned before=0,flushed=0;
    bool loader,cold,damaged=false,stopped=false;
    Lab(bool full,bool reset):loader(full),cold(reset){
        load("private/lan-candidate.bin",ram.rom,sizeof ram.rom);
        if(!loader){
            load("private/main.bin",ram.mem,0x3e9a40);
            memcpy(ram.sram,ram.rom+0x60ea8,0x2978);
        }
        memset(ram.mem+0x450000,0x55,0xb00000);
        memset(ring(),0xaa,65536);
        comp.connect_accessor("insn-memory",&ram);
        comp.connect_accessor("data-memory",&ram);
        comp.find_pin("reset!")->driven(1);
        exec=comp.find_pin("mercury-execute");sched=comp.find_pin("mercury-scheduler");
        if(!cold){
            cpu.set_h_ar(6,base);cpu.set_h_ar(7,0x3ffeffe4);cpu.set_h_dr(0,0x60184ba0);
            cpu.set_h_dr(14,0x60000);
        }
        unsigned start=cold?0x60000000:(loader?0x60060020:0x3ffc0098);
        cpu.set_h_pc_c(start,0);cpu.set_pc(start);
    }
    void run(uint32_t budget,bool until_packet=true){
        auto end=ticks+budget;
        while(ticks<end){
            if(wire.alarm && uint32_t(extra+ticks/8-be(wire.timer+4))<0x80000000u){
                comp.find_pin("irq_30")->driven(1);
                wire.alarm=false;++wire.wakes;
            }
            sched->driven(1);
            unsigned pc=cpu.get_pc();
            if(pc>=0x3ffc4000 && pc<0x3ffc4000+PORT_SIZE){
                if(!port_pc) cpu.check_threads();
                port_pc=pc;
            }
            else if(pc>=0x40450000 && pc<0x40450000+NET_SIZE){
                main_pc=pc;
                if(pc==0x40450000 && !before++){
                    assert(flushed==256);
                    assert(!memcmp(ram.mem+0x450000,ram.rom+0x3b0000,NET_SIZE));
                    assert(!memcmp(ram.sram+0x4000,ram.rom+0x3b0000+NET_SIZE,PORT_SIZE));
                    assert(!memcmp(ram.mem+0x980000,ram.rom+0x191000,APP_SIZE));
                    assert(!memcmp(ram.mem+0xa60000,ram.rom+0x200000,WAD_SIZE));
                    for(unsigned i=0x450000+NET_SIZE;i<BSS_END-base;i++) assert(!ram.mem[i]);
                    for(unsigned i=0;i<65536;i++) assert(!ring()[i]);
                    fprintf(stderr,"Boot, BSS, OCM, game and 256 cache flush requests OK after %llu steps\n",(unsigned long long)ticks);
                }
                if(pc==ET_ASSERT){
                    fprintf(stderr,"lwIP assertion at step %llu: %s\n",(unsigned long long)ticks,ram.mem+(cpu.get_h_dr(0)-base));
                    abort();
                }
            }else if(cold && ((pc>=0x60000000 && pc<0x600001d4) ||
                              (pc>=0x60060000 && pc<0x60060ea8))){
                main_pc=pc;
                if(pc==0x60060000) fprintf(stderr,"Reset selected boot at %08x\n",pc);
                if(pc==0x60060020){
                    assert(cpu.get_h_dr(14)==0x60000 && wire.wakes && wire.patterns);
                    wire.training=false;
                    fprintf(stderr,"DDR test returned, timer wakes %u patterns %u PLL %08x\n",
                        wire.wakes,wire.patterns,be(wire.pll));
                }
                if(ticks>10000000){fprintf(stderr,"early boot stalled at %08x\n",pc);abort();}
            }else if(loader && ((pc>=0x60060020 && pc<=0x600600f0) ||
                                (pc>=0x3ffc0000 && pc<0x3ffc2978))){
                main_pc=pc;
                if(pc==0x3ffc0000){
                    assert(be(wire.ocm)==1 && cpu.get_h_dr(0)==0x60063880);
                    assert(!memcmp(ram.sram,ram.rom+0x60ea8,0x2978));
                    fprintf(stderr,"Stock SRAM copy and archive pointer OK\n");
                }
                if(pc==0x3ffc0098){
                    static unsigned char expected[0x3e9a40];
                    load("private/main.bin",expected,sizeof expected);
                    assert(wire.id_reads==1 && cpu.get_h_dr(0)==0x60184ba0);
                    assert(!memcmp(ram.mem,expected,sizeof expected));
                    fprintf(stderr,"Target ARJ output identical to 7-Zip, steps %llu\n",(unsigned long long)ticks);
                }
                if(!(ticks%50000000)) fprintf(stderr,"loader %08x, steps %llu\n",pc,(unsigned long long)ticks);
            }else if(pc>=0x40980000 && pc<0x40980000+APP_SIZE) main_pc=pc;
            else if(pc>=0x60190000 && pc<0x60191000){
                if(pc==0x60190024)++flushed;
                if(pc==0x60190044){
                    assert(damaged && !wire.reads && !wire.sent && !before && !port_pc);
                    fprintf(stderr,"Copy check stopped before network startup at %llu steps\n",
                        (unsigned long long)ticks);
                    stopped=true;
                    return;
                }
            }else if(pc<0x3ffc0098 || pc>0x3ffc00a0){
                fprintf(stderr,"unexpected PC %08x after %08x / %08x, step %llu\n",pc,main_pc,port_pc,(unsigned long long)ticks);abort();
            }
            exec->driven(1);++ticks;
            cpu.check_access();
            if(until_packet && !wire.outgoing.empty()) break;
        }
    }
    void report(){
        fprintf(stderr,"steps %llu main %08x port %08x MDIO %u link %u RX %u TX %u drops %u underruns %u\n",
            (unsigned long long)ticks,main_pc,port_pc,wire.reads,be(ring()+4),be(ring()+16),be(ring()+20),be(ring()+8),be(ring()+12));
    }
};
bool Wire::idle() const{
    if(tx_begin || rx_begin || !incoming.empty() || sent!=be(ring()+20)) return false;
    for(unsigned i=0;i<8;i++) if(be(ring()+24+(32+i)*1540)) return false;
    return true;
}
#ifdef USE_SLIRP
#include "router.hpp"
#endif
static unsigned getword(){unsigned char b[4];if(fread(b,1,4,stdin)!=4)exit(0);return be(b);}
static void word(unsigned n){unsigned char b[4];put(b,n);assert(fwrite(b,1,4,stdout)==4);}
int main(int argc,char **argv){
    bool cold=argc>1 && !strcmp(argv[argc-1],"--reset");
    bool loader=cold || (argc==2 && !strcmp(argv[1],"--loader"));
    Lab lab(loader,cold);
    if(argc==3 && !strcmp(argv[1],"--damage")){
        /* Flip one bit only in the simulator's memory. */
        const unsigned starts[]={0x191000,0x200000,0x3b0000,0x3b0000+NET_SIZE};
        const char *names[]={"app","data","network","port"};
        for(unsigned i=0;i<4;i++) if(!strcmp(argv[2],names[i])){
            ram.rom[starts[i]+3]^=1;
            lab.damaged=true;
        }
        assert(lab.damaged);
        lab.run(12000000);
        assert(lab.stopped);
        return 0;
    }
    if(argc==3 && !strcmp(argv[2],"--unplugged")) wire.link=false;
    lab.run(loader?1400000000:(wire.link?25000000:10200000));
    lab.report();
    assert(wire.reads && lab.port_pc && lab.before);
    assert(wire.link?wire.sent!=0:(wire.sent==0 && !be(ring()+4)));
    if(argc==1 || (argc==2 && loader)) return 0;
#ifdef USE_SLIRP
    if(!strcmp(argv[1],"--router")) return router::run(lab);
#endif
    if(strcmp(argv[1],"--pipe")){fprintf(stderr,"unknown option or missing libslirp support\n");return 2;}
    for(;;){
        word(wire.outgoing.size());
        for(auto& b:wire.outgoing){word(b.size());assert(fwrite(b.data(),1,b.size(),stdout)==b.size());}
        wire.outgoing.clear();
        for(unsigned i=0;i<24;i+=4) word(be(ring()+i));
        word(ticks);fflush(stdout);
        auto n=getword();
        if(n==~0u) break;
        if(n){
            assert(n<=1514);
            Bytes frame(n);
            assert(fread(frame.data(),1,n,stdin)==n);
            frame.resize(std::max(size_t(60),frame.size())+4,0);
            wire.incoming.push_back(frame);
        }
        unsigned link=getword();
        wire.link=!!link;
        wire.speed=link==10?10:100;
        wire.delay=link==10?310:31;
        /* Skip idle time only. Jumping 125 ms halfway through a 10 Mbit/s
         * transmission would falsely trip the MAC's 5 ms deadline. */
        const unsigned skip=getword();
        if(wire.idle()) extra+=uint64_t(skip)*12000;
        lab.run(getword());
    }
    lab.report();
    return 0;
}
