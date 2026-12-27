/* Runs in SPI flash once per normal boot. This code only reads flash.
 * If firmware layout or copy checks disagree, launch the unmodified app. */
#include <stdint.h>
struct edit { uint32_t address, expected, replacement; };
#include "layout.h"

static int copy_words(const uint32_t *from, volatile uint32_t *to, uint32_t n,
                      uint32_t expected){
    uint32_t hash=0;
    while(n){
        uint32_t word=*from++;
        *to++=word;
        hash=((hash<<5)|(hash>>27))^word;
        n-=4;
    }
    return hash==expected;
}
void prepare(void){
    unsigned i;
    volatile uint32_t *bss;
    for(i=0;i<sizeof changes/sizeof changes[0];++i)
        if(*(volatile uint32_t *)changes[i].address != changes[i].expected) return;
    if(!copy_words((const uint32_t *)0x60191000,(uint32_t *)0x40980000,APP_SIZE,APP_HASH)) return;
    if(!copy_words((const uint32_t *)0x60200000,(uint32_t *)0x40a60000,WAD_SIZE,WAD_HASH)) return;
    for(bss=(uint32_t *)(0x40980000+APP_SIZE); bss<(uint32_t *)0x40a60000; ++bss)
        *bss=0;
    for(i=0;i<sizeof changes/sizeof changes[0];++i)
        *(volatile uint32_t *)changes[i].address=changes[i].replacement;
}
