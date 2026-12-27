/* Simulation layout. Read only the 64 KiB LZ4 blocks from modeled flash.
 * All size checks are independent of pointer wraparound. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
enum { LENGTH=3112488, BLOCK=65536 };
#ifdef ET_BOARD
/* Bootstrap stages compressed blocks in the as-yet unused libc heap. */
#define SOURCE 0x40a60000
static unsigned char *const wad=(unsigned char *)0x40ce0000;
#else
#define SOURCE 0x60200000
static unsigned char *const wad=(unsigned char *)0x404c0000;
#endif

static int runlength(const unsigned char **p, const unsigned char *end, unsigned n){
    if(n==15){
        unsigned x;
        do {
            if(*p>=end || n>BLOCK) return -1;
            x=*(*p)++;
            n+=x;
        } while(x==255);
    }
    return n;
}
static int decode(const unsigned char *p,unsigned n,unsigned char *dst,unsigned size){
    const unsigned char *end=p+n;
    unsigned pos=0;
    while(p<end){
        unsigned tag=*p++;
        unsigned count=runlength(&p,end,tag>>4);
        if(count>size-pos || count>(unsigned)(end-p)) return 0;
        memcpy(dst+pos,p,count);
        p+=count; pos+=count;
        if(p==end) return pos==size;
        if(end-p<2) return 0;
        unsigned distance=p[0]|((unsigned)p[1]<<8);
        p+=2;
        if(!distance || distance>pos) return 0;
        count=runlength(&p,end,tag&15);
        if(count>BLOCK || count+4>size-pos) return 0;
        count+=4;
        while(count--){
            dst[pos]=dst[pos-distance];
            pos++;
        }
    }
    return 0;
}
int load_game_data(void){
    const unsigned char *p=(const unsigned char *)SOURCE;
    const unsigned char *end=p+0x1e0000;
    for(unsigned pos=0;pos<LENGTH;pos+=BLOCK){
        if(end-p<4) return 0;
        unsigned n=((unsigned)p[0]<<24)|((unsigned)p[1]<<16)|(p[2]<<8)|p[3];
        p+=4;
        if(!n || n>(unsigned)(end-p)) return 0;
        if(!decode(p,n,wad+pos,LENGTH-pos<BLOCK?LENGTH-pos:BLOCK)) return 0;
        p+=n;
    }
    return 1;
}
size_t read_game_data(uint32_t pos,void *out,size_t count){
    if(pos>LENGTH || count>LENGTH-pos) return 0;
    memcpy(out,wad+pos,count);
    return count;
}
