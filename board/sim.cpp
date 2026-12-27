#define BOARD_LAB
#include "../net/model.hpp"
#include <vector>
#include <cstdlib>
#include <cstdio>
#include <unistd.h>
#include <string>

constexpr unsigned game=0x40980000, stack0=0x40510000, arg=0x40500000;
constexpr unsigned ret_pc=0x40500040;
struct edit { uint32_t address, expected, replacement; };
#include "layout.h"
static unsigned char *ptr(unsigned a,unsigned n){
    if(a<base || n>sizeof ram.mem || a-base>sizeof ram.mem-n){
        fprintf(stderr,"range %08x %u\n",a,n); abort();
    }
    return ram.mem+(a-base);
}
static unsigned u32(const unsigned char *p){
    return (unsigned(p[0])<<24)|(unsigned(p[1])<<16)|(p[2]<<8)|p[3];
}
static void put32(unsigned char *p,unsigned v){
    p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;
}
static size_t readfile(const char *file,unsigned char *dst,size_t cap){
    std::ifstream f(file,std::ios::binary|std::ios::ate);
    assert(f.good() && f.tellg()>0 && (size_t)f.tellg()<=cap);
    size_t n=f.tellg();
    f.seekg(0);
    f.read((char*)dst,n);
    assert((size_t)f.gcount()==n);
    return n;
}
struct Lab {
    Cpu cpu;
    sid::component& comp=cpu;
    sid::pin *exec, *sched;
    uint64_t count=0;
    unsigned low_stack=0x41000000;
    Lab(){
        comp.connect_accessor("insn-memory",&ram);
        comp.connect_accessor("data-memory",&ram);
        comp.find_pin("reset!")->driven(1);
        exec=comp.find_pin("mercury-execute");
        sched=comp.find_pin("mercury-scheduler");
    }
    void jump(unsigned pc){cpu.set_h_pc_c(pc,0);cpu.set_pc(pc);}
    void tick(){exec->driven(1);++count;}
    void bootstrap(bool valid) {
        memcpy(ram.sram,ram.rom+0x60ea8,0x2978);
        memset(ptr(game,0xe0000),0xa5,0xe0000);
        auto stock=std::vector<unsigned char>(ram.mem,ram.mem+0x3e9a40);
        cpu.set_h_ar(0,0);
        cpu.set_h_ar(6,base);
        cpu.set_h_ar(7,0x3ffeffe4);
        cpu.set_h_dr(0,0x60184ba0);
        jump(0x3ffc0098);
        unsigned flushes=0;
        for(unsigned n=0;n<8000000;++n){
            sched->driven(1);
            auto pc=cpu.get_pc();
            if(pc==base)break;
            if(pc==0x60190024)++flushes;
            if((pc<0x60190000||pc>=0x60191000) && (pc<0x3ffc0098||pc>=0x3ffc00a4)){
                fprintf(stderr,"unexpected boot address %08x\n",pc);abort();
            }
            tick();
        }
        assert(cpu.get_pc()==base && cpu.get_h_dr(15)==0x60184ba0 &&
               cpu.get_h_dr(0)==0x60184ba0 && cpu.get_h_ar(0)==0 &&
               cpu.get_h_ar(5)==0x3ffc00a4 && cpu.get_h_ar(7)==0x3ffeffe4);
        assert(flushes==256);
        if(valid){
            for(const auto& item:changes){
                auto p=stock.data()+(item.address-base);
                assert(u32(p)==item.expected);
                put32(p,item.replacement);
            }
            assert(!memcmp(ptr(game,APP_SIZE),ram.rom+0x191000,APP_SIZE));
            assert(!memcmp(ptr(0x40a60000,WAD_SIZE),ram.rom+0x200000,WAD_SIZE));
            for(unsigned i=APP_SIZE;i<0xe0000;i++)assert(*ptr(game+i,1)==0);
        }
        assert(!memcmp(stock.data(),ram.mem,stock.size()));
        fprintf(stderr,"Handoff to ipOS, RAM, register checks and %u flush requests OK (%s)\n",
                flushes,valid?"candidate":"unchanged fallback");
    }
    // Execute the IPOS file catalog, direct lookup, open and read functions
    // using the unpacked image. Replace only allocator and memory primitives.
    unsigned invoke(unsigned function, unsigned d0=0,unsigned d1=0,unsigned d2=0){
        cpu.set_h_ar(7,stack0);
        cpu.set_h_ar(5,ret_pc);
        cpu.set_h_dr(0,d0);cpu.set_h_dr(1,d1);cpu.set_h_dr(2,d2);
        for(unsigned i:{0u,1u,2u,6u})cpu.set_h_ar(i,i*42);
        jump(function);
        uint64_t end=count+220000000;
        while(count<end){
            sched->driven(1);
            unsigned pc=cpu.get_pc();
            if(pc==ret_pc){
                assert(cpu.get_h_ar(7)==stack0);
                for(unsigned i:{0u,1u,2u,6u})assert(cpu.get_h_ar(i)==i*42);
                return cpu.get_h_dr(0);
            }
            if(pc==0x400cac74 || pc==0x400cac1c || pc==0x400564ec ||
               pc==0x3ffc2234 || pc==0x3ffc2ab4 || pc==0x3ffc14a8 || pc==0x4005c020){
                unsigned a=cpu.get_h_dr(0),b=cpu.get_h_dr(1),c=cpu.get_h_dr(2),r=0;
                switch(pc){
                case 0x400cac74: r=u32(ptr(a,4));break;
                case 0x400cac1c: assert(c==128);memcpy(ptr(b,c),ptr(a,c),c);break;
                case 0x400564ec: assert(b==188*416);r=0x40580000;break;
                case 0x3ffc2234: assert(b==8);r=0x40520000;break;
                case 0x3ffc2ab4:case 0x3ffc14a8:
                    assert(c<90000);memcpy(ptr(a,c),ptr(b,c),c);r=a;break;
                case 0x4005c020:{
                    assert(a>=arg && a<arg+56);
                    auto p=(const unsigned char *)memchr(ptr(a,arg+56-a),b,strlen((const char*)ptr(a,1)));
                    if(p)r=base+(p-ram.mem);
                    break;
                }}
                cpu.set_h_dr(0,r);jump(cpu.get_h_ar(5));continue;
            }
            if(!((pc>=game && pc<0x409e0000) || (pc>=0x40086350 && pc<0x4008697c))){
                fprintf(stderr,"out of text %08x at %llu\n",pc,(unsigned long long)count);abort();
            }
            unsigned sp=cpu.get_h_ar(7);
            if(sp>=0x40f00000)low_stack=std::min(low_stack,sp);
            tick();
        }
        fprintf(stderr,"step limit at %08x\n",cpu.get_pc());abort();
    }
    void startup(bool exercise){
        assert(readfile("private/board-candidate.bin",ram.rom,sizeof ram.rom)==sizeof ram.rom);
        assert(readfile("private/main.bin",ram.mem,0x3e9a40)==0x3e9a40);
        if(exercise){
            ram.rom[0x191004]^=1;
            bootstrap(false);
            ram.rom[0x191004]^=1;
            ram.rom[0x208000]^=1;
            bootstrap(false);
            ram.rom[0x208000]^=1;
        }
        bootstrap(true);
        put32(ram.sram+0x13d34,0x4016ddf8);
        invoke(0x40086350);
        assert(u32(ptr(0x40441fb8,4))==0x40580000);
        fprintf(stderr,"ipOS resource table initialized\n");
    }
    unsigned lookup(const std::string& path){
        assert(path.size()<56);
        strcpy((char*)ptr(arg,56),path.c_str());
        return invoke(0x400868b0,arg);
    }
    std::vector<unsigned char> fetch(const std::string& path){
        auto handle=lookup(path);
        if(!handle)return {};
        auto f=ptr(u32(ptr(handle,4)),416);
        unsigned len=u32(f+24);
        assert(u32(f)==0 && len && len<90000);
        unsigned direct=invoke(0x40086884,arg);
        assert(direct==u32(f+28));
        invoke(0x40086914,handle,0x40530000,len);
        assert(u32(ptr(handle+4,4))==len);
        auto p=ptr(0x40530000,len);
        assert(!memcmp(p,ptr(direct,len),len));
        return {p,p+len};
    }
};
static void send_bytes(int fd,const void *src,size_t n){
    auto p=(const unsigned char *)src;
    while(n){
        ssize_t z=write(fd,p,n);
        if(z<=0)exit(1);
        n-=z;p+=z;
    }
}
int main(int argc,char **argv){
    bool serve=argc==2 && !strcmp(argv[1],"--serve");
    int out=dup(1);
    dup2(2,1);
    Lab lab;
    lab.startup(!serve);
    auto image=lab.fetch("/Images/bg_header.png");
    assert(image.size()==2642 && !memcmp(image.data(),ptr(0x4032c6c0,2642),2642));
    if(serve){
        std::string path;
        while(std::getline(std::cin,path)){
            if(path.size()>=56) return 9;
            auto res=lab.fetch(path);
            unsigned char num[4];put32(num,res.size());
            send_bytes(out,num,4);send_bytes(out,res.data(),res.size());
        }
        return 0;
    }
    assert(!lab.lookup("/existing.gif"));
    assert(!lab.lookup("/et123a.gif"));
    auto ui=lab.fetch("/tone.html");
    assert(ui==lab.fetch("test.shtml"));
    std::string s(ui.begin(),ui.end());
    assert(s.find("By Apothic TECH and Astra")!=std::string::npos);
    assert(s.find("Växeltoast")!=std::string::npos);
    fprintf(stderr,"ipOS lookup fallback and UI OK, %zu bytes\n",ui.size());
    unsigned start_x=0,start_y=0,start_angle=0,start_ammo=0,nz=0;
    bool moved=false,turned=false,shot=false;
    for(unsigned i=1;i<=55;i++){
        unsigned input=i<4?0:i<25?16:i<34?2:i<45?8:0;
        char path[40];snprintf(path,sizeof(path),"/et%08x%06x21.gif",i,input);
        auto res=lab.fetch(path);
        const auto p=res.data();
        assert(res.size()>=65064 && u32(p)==0x45543031 && u32(p+4)==i && u32(p+32)==input);
        if(u32(p+36)) {fprintf(stderr,"game error %u at %u\n",u32(p+36),i);return 1;}
        assert(u32(p+8)==65537);
        unsigned hash=0;
        for(unsigned j=1064;j<65064;j++)hash=31*hash+p[j];
        unsigned ammo=u32(p+16), x=u32(p+20), y=u32(p+24), a=u32(p+28);
        for(unsigned j=65064;j<res.size();j++)nz+=!!p[j];
        if(i==1){
            start_x=x;start_y=y;start_angle=a;start_ammo=ammo;
            static unsigned char wad[3112488];
            assert(readfile("private/e1m1.wad",wad,sizeof(wad))==sizeof(wad));
            assert(!memcmp(wad,ptr(0x40ce0000,sizeof(wad)),sizeof(wad)));
            fprintf(stderr,"target WAD OK\n");
        }
        assert(res==lab.fetch(path));
        shot|=ammo<start_ammo; moved|=x!=start_x||y!=start_y;turned|=a!=start_angle;
        fprintf(stderr,"frame %2u pixels %08x tic %u ammo %u x %08x y %08x angle %08x pcm %u steps %llu\n",
            i,hash,u32(p+12),ammo,x,y,a,nz,(unsigned long long)lab.count);
    }
    assert(shot && moved && turned && nz && lab.low_stack>0x40fd8000);
    fprintf(stderr,"E1M1 fire movement rotation PCM OK, stack %08x\n",lab.low_stack);
}
