// Feed only our own linked test code into the Ubicom SID CPU component.
#include "ubicom32bf.h"
#include <fstream>
#include <cassert>

static const unsigned base = 0x40000000;
struct Ram : public sidutil::byte_bus {
#ifdef BOARD_LAB
    unsigned char mem[16<<20], rom[4<<20], sram[192<<10];
    unsigned char cache[512];
#elif defined(GAME_LAB)
    unsigned char mem[8<<20];
    unsigned char rom[0x260000];
#else
    unsigned char mem[0x20000];
#endif
    unsigned char hrt[512];
    sid::bus::status read(sid::host_int_4 addr,sid::big_int_8& v) throw() {
        uint64_t value=0;
        for(unsigned j=0;j<8;j++) {
            sid::host_int_1 b;
            if(read_data(addr+j,b)!=sid::bus::ok) return sid::bus::unmapped;
            value=(value<<8)|b;
        }
        v=value;
        return sid::bus::ok;
    }
    sid::bus::status write(sid::host_int_4 addr,sid::big_int_8 v) throw() {
        for(unsigned j=0;j<8;j++)
            if(write_data(addr+j,v.integer_value()>>((8-1-j)*8))!=sid::bus::ok) return sid::bus::unmapped;
        return sid::bus::ok;
    }
    sid::bus::status read(sid::host_int_4 addr,sid::big_int_4& v) throw() {
        uint64_t value=0;
        for(unsigned j=0;j<4;j++) {
            sid::host_int_1 b;
            if(read_data(addr+j,b)!=sid::bus::ok) return sid::bus::unmapped;
            value=(value<<8)|b;
        }
        v=value;
        return sid::bus::ok;
    }
    sid::bus::status write(sid::host_int_4 addr,sid::big_int_4 v) throw() {
        for(unsigned j=0;j<4;j++)
            if(write_data(addr+j,v.integer_value()>>((4-1-j)*8))!=sid::bus::ok) return sid::bus::unmapped;
        return sid::bus::ok;
    }
    sid::bus::status read(sid::host_int_4 addr,sid::big_int_2& v) throw() {
        uint64_t value=0;
        for(unsigned j=0;j<2;j++) {
            sid::host_int_1 b;
            if(read_data(addr+j,b)!=sid::bus::ok) return sid::bus::unmapped;
            value=(value<<8)|b;
        }
        v=value;
        return sid::bus::ok;
    }
    sid::bus::status write(sid::host_int_4 addr,sid::big_int_2 v) throw() {
        for(unsigned j=0;j<2;j++)
            if(write_data(addr+j,v.integer_value()>>((2-1-j)*8))!=sid::bus::ok) return sid::bus::unmapped;
        return sid::bus::ok;
    }
    sid::bus::status write_data(sid::host_int_4 addr,sid::host_int_1 val) throw() {
#ifdef LAN_LAB
        if(lab_write(addr,val)) return sid::bus::ok;
#endif
        if(addr>=0x800 && addr<0xa00) { hrt[addr-0x800]=val; return sid::bus::ok; }
#ifdef BOARD_LAB
        if(addr-0x3ffc0000<sizeof sram){sram[addr-0x3ffc0000]=val;return sid::bus::ok;}
        if(addr-0x01000500<sizeof cache){cache[addr-0x01000500]=val;return sid::bus::ok;}
#endif
        if (addr-base>=sizeof mem) return sid::bus::unmapped;
        mem[addr-base]=val;
        return sid::bus::ok;
    }
    sid::bus::status read_data(sid::host_int_4 addr,sid::host_int_1& val) throw() {
#ifdef LAN_LAB
        if(lab_read(addr,val)) return sid::bus::ok;
#endif
        if(addr>=0x800 && addr<0xa00) { val=hrt[addr-0x800]; return sid::bus::ok; }
#ifdef BOARD_LAB
        if(addr-0x3ffc0000<sizeof sram){val=sram[addr-0x3ffc0000];return sid::bus::ok;}
        if(addr-0x60000000<sizeof rom){val=rom[addr-0x60000000];return sid::bus::ok;}
        if(addr-0x01000500<sizeof cache){
            val=cache[addr-0x01000500];
            if(addr==0x01000613)val=1;
            if(addr==0x0100060f)val=2;
            return sid::bus::ok;
        }
#elif defined(GAME_LAB)
        if (addr-0x60190000<sizeof rom){val=rom[addr-0x60190000];return sid::bus::ok;}
#endif
        if (addr-base>=sizeof mem) return sid::bus::unmapped;
        val=mem[addr-base];
        return sid::bus::ok;
    }
};
static Ram ram;
static unsigned steps;
struct Cpu : public ubicom32bf::ubicom32bf_cpu {
    Cpu() : ubicom32bf_cpu(1) {}
    using ubicom32bf_cpu::set_h_pc_c;
    using ubicom32bf_cpu::set_h_ar;
    using ubicom32bf_cpu::get_h_ar;
    using ubicom32bf_cpu::set_h_dr;
    using ubicom32bf_cpu::get_h_dr;
};
