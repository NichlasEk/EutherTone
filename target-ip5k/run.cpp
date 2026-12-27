#define GAME_LAB
#include "../net/model.hpp"
#include <vector>
#include <cstdlib>
#include <cstdio>
#include "frame.h"

const unsigned svc=base+0xf0000, traps=svc+0x1000;
static unsigned char *ptr(unsigned a,unsigned n){
    if(a<base || n>sizeof ram.mem || a-base>sizeof ram.mem-n) {
        fprintf(stderr,"range %08x %u\n",a,n);
        abort();
    }
    return ram.mem+(a-base);
}
static void word(unsigned a,unsigned v){
    unsigned char *p=ptr(a,4);
    for(int i=0;i<4;i++) p[i]=v>>(24-8*i);
}
static unsigned field(unsigned descriptor,unsigned offset){
    auto p=ptr(descriptor+4*offset,4);
    return unsigned(p[0])<<24|p[1]<<16|p[2]<<8|p[3];
}
static unsigned load(const char *file,unsigned char *dst,size_t cap){
    std::ifstream f(file,std::ios::binary);
    f.read((char*)dst,cap);
    assert(f.gcount()>0 && (size_t)f.gcount()<cap);
    return f.gcount();
}
static unsigned char wad[4200000];
int main(int argc,char **argv){
    assert(argc==4);
    std::ifstream payload(argv[3],std::ios::binary);
    payload.read((char*)ram.rom,sizeof ram.rom);
    assert(payload.gcount()==sizeof ram.rom);
    unsigned image=load(argv[1],ram.mem,0xf0000);
    assert(!memcmp(ram.mem,ram.rom,image));
    unsigned size=load(argv[2],wad,sizeof wad);
    for(unsigned i=0;i<11;i++) word(svc+i*4,traps+i*4);
    word(svc+20,size);
    word(svc+24,base+0x100000);
    word(svc+28,0x3c0000);
    Cpu cpu;
    sid::component& comp=cpu;
    comp.connect_accessor("insn-memory",&ram);
    comp.connect_accessor("data-memory",&ram);
    comp.find_pin("reset!")->driven(1);
    cpu.set_h_pc_c(base,0);
    cpu.set_pc(base);
    cpu.set_h_ar(7,base+sizeof(ram.mem)-16);
    cpu.set_h_dr(0,svc);
    auto step=comp.find_pin("mercury-execute");
    auto sched=comp.find_pin("mercury-scheduler");
    unsigned ms=0,frames=0,reads=0,bytes=0,nonzero=0,previous=0,same=0;
    unsigned events=0;
    for(steps=0;steps<500000000;steps++){
        sched->driven(1);
        unsigned pc=cpu.get_pc();
        if (steps%5000000==0) fprintf(stderr,"step %u pc %08x reads %u frames %u ms %u\n",steps,pc,reads,frames,ms);
        same=pc==previous?same+1:0; previous=pc;
        if(same>1000) return 7;
        if(pc-base<image){ step->driven(1); continue; }
        if(pc<traps || pc>=traps+44){
            fprintf(stderr,"unexpected PC %08x at %u\n",pc,steps);
            return 3;
        }
        unsigned a=cpu.get_h_dr(0),b=cpu.get_h_dr(1),c=cpu.get_h_dr(2),r=0;
        switch((pc-traps)/4){
          case 0: r=ms++; break;
          case 1: ms+=a;break;
          case 2:{
              assert(b==320 && c==200);
              assert(field(a,ET_EPISODE)==1 && field(a,ET_MAP)==1);
              if(!frames) {
                  assert(!memcmp(wad,ptr(0x404c0000,size),size));
                  fprintf(stderr,"WAD verified in target RAM: %u bytes\n",size);
              }
              auto p=ptr(field(a,ET_PIXELS),64000);
              unsigned hash=0;
              for(unsigned j=0;j<64000;j++)hash=hash*31+p[j];
              ++frames;
              fprintf(stderr,"frame %u pixels %08x steps %u ms %u reads %u bytes %u pcm %u\n",frames,hash,steps,ms,reads,bytes,nonzero);
              if(frames>=90)return nonzero && field(a,ET_AMMO)<50?0:8;
              break;
          }
          case 3:
              if((frames>=42 && events==0)||(frames>=65 && events==1)){
                  word(a,events==0?0x1a3:0xa3);
                  events++; r=1;
              }
              break;
          case 4:
              abort(); // host WAD callback forbidden in this test
          case 8: fwrite(ptr(a,b),1,b,stderr); break;
          case 9: fprintf(stderr,"exit %u\n",a);return 4;
          case 10:{
              auto pcm=ptr(a,b*4);
              for(unsigned j=0;j<4*b;j++) nonzero+=pcm[j]!=0;
              break;
          }
          default:return 5;
        }
        cpu.set_h_dr(0,r);
        unsigned ret=cpu.get_h_ar(5);
        cpu.set_h_pc_c(ret,0);
        cpu.set_pc(ret);
    }
    return 6;
}
