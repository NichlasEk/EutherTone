/* Lab ABI: RAM and callbacks supplied by a loader or by the CPU model.
 * This is not a reset vector. The loader must initialize BSS and stack. */
#include "platform.h"
#include "doomgeneric.h"
#include "i_video.h"
#include "doomstat.h"
#include "frame.h"
#include <string.h>
const struct et_doom_services *et_services;
et_mheg_sender et_melody_sender;
void et_mheg_send_pistol(et_mheg_sender unused) {(void)unused;}
void DG_Init(void) {}
void DG_SetWindowTitle(const char *s){(void)s;}
void DG_SleepMs(uint32_t ms){et_services->sleep_ms(ms);}
uint32_t DG_GetTicksMs(void){return et_services->milliseconds();}
int DG_GetKey(int *pressed,unsigned char *key){
    uint32_t v;
    if(!et_services->poll_remote(&v)) return 0;
    *pressed=(v>>8)&1; *key=v; return 1;
}
void DG_DrawFrame(void){
    player_t *p=&players[consoleplayer];
    mobj_t *m=gamestate==GS_LEVEL ? p->mo : NULL;
    const uint32_t frame[ET_FIELDS]={
        (uintptr_t)DG_ScreenBuffer, (uintptr_t)colors, gameepisode, gamemap,
        leveltime, p->ammo[0], m ? m->x : 0, m ? m->y : 0, m ? m->angle : 0
    };
    et_services->present(frame,320,200);
}
extern int load_game_data(void);
extern size_t read_game_data(uint32_t,void *,size_t);
static struct et_doom_services board;
#ifdef ET_BOARD
#define ZONE_MB "2"
#else
#define ZONE_MB "3"
#endif
void start_game(const struct et_doom_services *svc){
    static char *argv[]={"tone","-iwad","e1m1.wad","-warp","1","1","-skill","2","-nomusic","-mb",ZONE_MB,"-nogui",0};
    board=*svc;
    et_services=&board;
    if (!load_game_data()) svc->stop(21);
    board.wad_size=3112488;
    board.read_wad=read_game_data;
    doomgeneric_Create(12,argv);
#ifndef ET_BOARD
    for(;;) doomgeneric_Tick();
#endif
}
int isatty(int fd){return fd>=0 && fd<=2;}
