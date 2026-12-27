#include "model.hpp"
static unsigned run(Cpu& cpu,unsigned address,
                    unsigned d0,unsigned d1,unsigned d2,unsigned d3) {
    cpu.set_h_pc_c(address,0);
    cpu.set_pc(address);
    cpu.set_h_ar(5,base+0xff0);
    cpu.set_h_ar(7,base+0x1fff0);
    cpu.set_h_dr(0,d0);
    cpu.set_h_dr(1,d1);
    cpu.set_h_dr(2,d2);
    cpu.set_h_dr(3,d3);
    sid::pin *step=static_cast<sid::component&>(cpu).find_pin("mercury-execute");
    assert(step);
    sid::pin *sched=static_cast<sid::component&>(cpu).find_pin("mercury-scheduler");
    assert(sched);
    for(unsigned i=0;i<8000;++i) {
        sched->driven(1);
        if(cpu.get_pc()==base+0xff0) return cpu.get_h_dr(0);
        step->driven(1);
        steps++;
        if(cpu.get_pc()==base+0xff0) return cpu.get_h_dr(0);
    }
    std::cerr << "No return at PC " << std::hex << cpu.get_pc() << std::endl;
    abort();
}
int main(int argc,char** argv) {
    assert(argc==5 || argc==6);
    std::ifstream in(argv[1],std::ios::binary);
    in.read((char*)ram.mem,0xf00);
    assert(in.gcount()>0 && in.gcount()<0xf00);
    unsigned input=strtoul(argv[2],0,16);
    Cpu cpu;
    static_cast<sid::component&>(cpu).connect_accessor("insn-memory",&ram);
    static_cast<sid::component&>(cpu).connect_accessor("data-memory",&ram);
    static_cast<sid::component&>(cpu).find_pin("reset!")->driven(1);
    static_cast<sid::component&>(cpu).set_attribute_value("step-insn-count","1");
    unsigned sw=strtoul(argv[3],0,16);
    unsigned hit=strtoul(argv[4],0,16);
    assert(run(cpu,hit,4,12,10,0)==0x0a0301);
    assert(run(cpu,hit,2,17,10,0)==0x640200);
    if(argc==6) {
        unsigned board,key;
        std::cout << "READY" << std::endl;
        while(std::cin>>board>>key) {
            unsigned next;
            if (board>511) {
                unsigned error;
                if (!(std::cin>>error)) return 1;
                next=run(cpu,hit,board-512,key,error,0);
            } else next=run(cpu,sw,board,key,0,0);
            std::cout << "BOARD " << next << std::endl;
        }
        return 0;
    }
    const unsigned masks[]={11,23,38,89,186,308,200,464,416};
    for(unsigned i=0;i<9;i++)
        assert(run(cpu,sw,341,i+1,0,0)==(341^masks[i]));
    for(unsigned i=0;i<64000;i++) ram.mem[0x2000+i]=(i*17+i/127)&255;
    unsigned char *p=ram.mem+0x1000;
    for(unsigned strip=0;strip<50;strip++) {
        if (strip%10==0) std::cerr << "Strip " << strip << std::endl;
        assert(run(cpu,base,base+0x1000,base+0x2000,0x12345678,strip)==1290);
        assert(!memcmp(p,"ETV\1\x12\x34\x56\x78",8));
        assert(p[8]==strip && p[9]==50);
        assert(!memcmp(p+10,ram.mem+0x2000+1280*strip,1280));
    }
    memcpy(p,"ETI\1\0\0\0\1\x12\x34",10);
    assert(run(cpu,input,base+0x1000,10,base+0x1800,0)==0x1234);
    assert(run(cpu,input,base+0x1000,10,base+0x1800,0)==0xffffffff);
    std::cout << "SID Mars: 50 strips, 64000 bytes, input + duplicate OK, steps " << steps << std::endl;
}
