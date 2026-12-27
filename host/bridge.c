/* Native DoomGeneric platform. Indexed video and EutherTV stereo DMX effects.
 * Stream to the local viewer, 2-byte key events in the opposite direction. */
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "doomgeneric.h"
#include "i_video.h"
#include "platform.h"

static int output;
static int16_t samples[2*9600];
static size_t frames;
static struct timespec start;
static uint32_t last;
static void emit(const void *src,size_t n) {
    const unsigned char *p=src;
    while(n) {
        ssize_t r=write(output,p,n);
        if(r<0 && errno==EINTR) continue;
        if(r<=0) _exit(1);
        p+=r; n-=r;
    }
}
static void pcm(const int16_t *src,size_t n) {
    if(frames+n>9600) frames=0;
    memcpy(samples+frames*2,src,n*4);
    frames+=n;
}
static const struct et_doom_services board={.milliseconds=DG_GetTicksMs,.pcm=pcm};
const struct et_doom_services *et_services=&board;
et_mheg_sender et_melody_sender;
void et_mheg_send_pistol(et_mheg_sender unused) {(void)unused;}
void DG_Init(void) {}
void DG_SetWindowTitle(const char *s){(void)s;}
void DG_SleepMs(uint32_t ms){usleep(ms*1000u);}
uint32_t DG_GetTicksMs(void){
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    return (now.tv_sec-start.tv_sec)*1000+(now.tv_nsec-start.tv_nsec)/1000000;
}
int DG_GetKey(int *pressed,unsigned char *key){
    static unsigned char event[2];
    static int used;
    int n=read(0,event+used,2-used);
    if(n==0) _exit(0);
    if(n<0) return 0;
    used+=n;
    if(used<2) return 0;
    used=0; *pressed=event[0]; *key=event[1];
    return 1;
}
void DG_DrawFrame(void){
    uint32_t now=DG_GetTicksMs();
    if(now-last<25) return;
    last=now;
    unsigned char head[4]={'E','T',frames&255,frames>>8};
    emit(head,4);
    emit(colors,1024);
    emit(DG_ScreenBuffer,64000);
    emit(samples,frames*4);
    frames=0;
}
int main(int argc,char **argv){
    output=dup(1);
    dup2(2,1);
    fcntl(0,F_SETFL,O_NONBLOCK);
    setvbuf(stdout,NULL,_IONBF,0);
    clock_gettime(CLOCK_MONOTONIC,&start);
    doomgeneric_Create(argc,argv);
    for(;;) doomgeneric_Tick();
}
