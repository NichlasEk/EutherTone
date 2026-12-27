/* ipOS ROMFS extension. Only the local, fixed resources below are synthetic.
 * Each unique frame name carries a complete input snapshot. Repeated opens
 * during the same HTTP response must not trigger an additional game tic. */
#include <stdint.h>
#include <stddef.h>
#include <setjmp.h>
#include <string.h>
#include "platform.h"
#include "doomgeneric.h"
#include "doomstat.h"
#include "g_game.h"
#include "frame.h"
#include "client.h"

extern void start_game(const struct et_doom_services *);
extern void M_ClearMenus(void);

volatile unsigned et_busy;
struct resource {
    uint32_t type, parent, prev, child, stamp, spare, size;
    const void *data;
    char name[128];
    uint16_t name16[128];
};
typedef char resource_size_check[sizeof(struct resource)==416 ? 1 : -1];

enum { AUDIO_MAX=4800, RESET_GAME=1u<<23 };
struct packet {
    uint32_t magic, seq, episode_map, tics, ammo, x, y, angle, buttons, status;
    unsigned char palette[1024], pixels[64000], pcm[AUDIO_MAX*4];
};
struct slot { struct resource file; struct packet f; };
/* Front and back stay stable across a possible metadata lookup and open. */
static struct slot slots[2], *current;
static struct resource homepage, info;
static uint32_t now_ms, held, requested, samples, failed, started, renders;
static jmp_buf bailout;
static const unsigned char keys[]={
    160,173,161,172,163,174,182,175,9,27,162,13,121,110,49,50,51,52,53,54,55
};

static struct resource *file(struct resource *f,const char *name,const void *data,size_t n){
    unsigned i;
    f->data=data;
    f->size=n;
    for(i=0; i<127 && name[i]; ++i){
        f->name[i]=name[i];
        f->name16[i]=(unsigned char)name[i];
    }
    f->name[i]=0; f->name16[i]=0;
    return f;
}

static uint32_t ticks(void){return now_ms;}
static void wait_ms(uint32_t n){now_ms+=n?n:1;}
static int poll(uint32_t *out){
    unsigned i;
    uint32_t changes=held^requested;
    if(!changes) return 0;
    for(i=0;i<sizeof(keys);++i){
        uint32_t bit=1u<<i;
        if(changes&bit){
            held^=bit;
            *out=keys[i]|((held&bit)?256u:0);
            return 1;
        }
    }
    return 0;
}
static void fail(int status){
    failed=status?(unsigned)status:1;
    longjmp(bailout,1);
}
static void quiet(const void *p,size_t n){(void)p;(void)n;}
static void sound(const int16_t *src,size_t frames){
    unsigned i;
    unsigned char *p=current->f.pcm+4*samples;
    if(frames>AUDIO_MAX-samples) frames=AUDIO_MAX-samples;
    for(i=0;i<frames*2;++i){
        uint16_t s=(uint16_t)src[i];
        *p++=s; *p++=s>>8;
    }
    samples+=frames;
}
static void video(const uint32_t *frame,unsigned w,unsigned h){
    struct packet *p=&current->f;
    if(w!=320 || h!=200) fail(22);
    memcpy(p->pixels,(const void *)frame[ET_PIXELS],sizeof(p->pixels));
    memcpy(p->palette,(const void *)frame[ET_PALETTE],sizeof(p->palette));
    p->episode_map=(frame[ET_EPISODE]<<16)|frame[ET_MAP];
    p->tics=frame[ET_TICS];
    p->ammo=frame[ET_AMMO];
    p->x=frame[ET_X]; p->y=frame[ET_Y]; p->angle=frame[ET_ANGLE];
    ++renders;
}
static const struct et_doom_services svc={
    .milliseconds=ticks,.sleep_ms=wait_ms,.present=video,.poll_remote=poll,
    .heap=(void *)0x40a60000,.heap_size=0x280000,.log=quiet,.stop=fail,.pcm=sound
};

static struct resource *step(const char *name,uint32_t seq,uint32_t input,unsigned dt){
    unsigned i;
    if(current) {
        for(i=0;i<2;++i) {
            if(slots[i].file.size && !strcmp(slots[i].file.name,name)) return &slots[i].file;
        }
    }
    current=current==slots ? slots+1 : slots;
    current->f.magic=0x45543031; /* ET01, all header fields big endian */
    current->f.seq=seq;
    current->f.buttons=input;
    samples=0; renders=0;
    requested=input&((1u<<sizeof(keys))-1);
    if(!failed && !setjmp(bailout)){
        if(!started){
            now_ms=1;
            start_game(&svc);
            started=1;
        } else {
            if(input&RESET_GAME) {
                M_ClearMenus();
                G_DeferedInitNew(sk_easy,1,1);
            }
            now_ms+=dt<29?29:dt>100?100:dt;
            doomgeneric_Tick();
        }
        if(!renders) fail(23);
    }
    current->f.status=failed;
    return file(&current->file,name,&current->f,offsetof(struct packet,pcm)+4*samples);
}
struct resource *et_route(const char *path){
    static const char about[]="EutherTone NPA201E 0C / IP5100U / ET01\nBy Apothic TECH and Astra\n";
    uint32_t seq=0, input=0, dt=0;
    unsigned i;
    if(!path) return NULL;
    if(*path=='/' || *path=='\\') ++path;
    if(!strcmp(path,"tone.html") || !strcmp(path,"test.shtml"))
        return file(&homepage,path,ui,sizeof(ui)-1);
    if(!strcmp(path,"tone.txt")) return file(&info,path,about,sizeof(about)-1);
    if(path[0]!='e' || path[1]!='t') return NULL;
    /* etSSSSSSSSKKKKKKTT.gif -- unique ID, pressed bits, elapsed ms. */
    for(i=2;i<18;i++){
        unsigned digit=(unsigned char)path[i];
        if(digit>='0' && digit<='9') digit-='0';
        else if(digit>='a' && digit<='f') digit=digit-'a'+10;
        else return NULL;
        if(i<10) seq=(seq<<4)|digit;
        else if(i<16) input=(input<<4)|digit;
        else dt=(dt<<4)|digit;
    }
    if(strcmp(path+18,".gif") || (input&0x600000)) return NULL;
    return step(path,seq,input,dt);
}
