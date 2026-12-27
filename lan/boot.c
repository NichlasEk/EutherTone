#include <stdint.h>
#include "boot.h"
static int copy(uint32_t src,uint32_t dst,uint32_t len,uint32_t expected){
    const uint32_t *p=(const uint32_t *)src;
    volatile uint32_t *q=(volatile uint32_t *)dst;
    uint32_t hash=0;
    for(unsigned i=0;i<len/4;i++) q[i]=p[i];
    /* OCM code-bank read also drains outstanding instruction writes. */
    for(unsigned i=0;i<len/4;i++) hash=((hash<<5)|(hash>>27))^q[i];
    return hash==expected;
}
static void zero(uint32_t start,uint32_t limit){
    while(start<limit){ *(volatile uint32_t *)start=0; start+=4; }
}
int prepare(void){
    if(!copy(0x60191000,0x40980000,APP_SIZE,APP_HASH) ||
       !copy(0x60200000,0x40a60000,WAD_SIZE,WAD_HASH) ||
       !copy(0x603b0000,0x40450000,NET_SIZE,NET_HASH) ||
       !copy(0x603b0000+NET_SIZE,0x3ffc4000,PORT_SIZE,PORT_HASH))
        return 0;
    zero(0x40980000+APP_SIZE,0x40a60000);
    zero(0x40450000+NET_SIZE,BSS_END);
    zero(0x3ffd0000,0x3ffe0000);
    return 1;
}
