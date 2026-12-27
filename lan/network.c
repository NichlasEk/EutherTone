/* One lwIP NO_SYS event loop. There is no ipOS, provisioning or DHCP server. */
#include <string.h>
#include "lwip/init.h"
#include "lwip/dhcp.h"
#include "lwip/netif.h"
#include "lwip/etharp.h"
#include "lwip/apps/mdns.h"
#include "lwip/timeouts.h"
#include "netif/ethernet.h"
#include "port.h"

#define HOST "euthertone"
const unsigned char et_mac[6]={0x02,0x45,0x54,0x51,0x00,0x0c};
static struct netif nic;
static unsigned rx,tx;
static uint32_t rng=0x45544852;
static const char *volatile problem;

void et_assert(const char *msg){
    problem=msg;
    for(;;) {}
}
u32_t sys_now(void){return clock_ms();}
uint32_t et_random(void){
    /* Jitter for DHCP transactions, mDNS probes and TCP ports. */
    rng ^= rng<<13; rng ^= rng>>17; rng ^= rng<<5;
    return rng;
}

static err_t transmit(struct netif *n, struct pbuf *p){
    struct packet *slot=&eth.tx[tx];
    uint32_t size=p->tot_len;
    if(!eth.active || size<14 || size>1514) return ERR_IF;
    if(slot->size){
        uint32_t t=sys_now();
        do {
            if(!eth.active || sys_now()-t>5) return ERR_IF;
        } while(slot->size);
    }
    if(pbuf_copy_partial(p,slot->data,size,0)!=size) return ERR_IF;
    if(size<60){
        memset((char *)slot->data+size,0,60-size);
        size=60;
    }
    __asm__ volatile("":::"memory");
    slot->size=size;
    tx=(tx+1)%TX_COUNT;
    return ERR_OK;
}

static err_t setup(struct netif *n){
    n->name[0]='e'; n->name[1]='t';
    n->output=etharp_output;
    n->linkoutput=transmit;
    n->hwaddr_len=6;
    memcpy(n->hwaddr,et_mac,6);
    n->mtu=1500;
    n->flags=NETIF_FLAG_BROADCAST|NETIF_FLAG_ETHARP|NETIF_FLAG_IGMP;
    netif_set_hostname(n,HOST);
    return ERR_OK;
}

static void receive(void){
    struct packet *slot=&eth.rx[rx];
    unsigned size=slot->size;
    struct pbuf *p=NULL;
    if(!size) return;
    __asm__ volatile("":::"memory");
    if(size>=14 && size<=1514 && ((*(unsigned char *)slot->data&1) ||
                                  !memcmp(slot->data,et_mac,6))){
        p=pbuf_alloc(PBUF_RAW,size,PBUF_POOL);
        if(p && pbuf_take(p,slot->data,size)!=ERR_OK){
            pbuf_free(p);
            p=NULL;
        }
    }
    __asm__ volatile("":::"memory");
    slot->size=0;
    rx=(rx+1)%RX_COUNT;
    if(p && nic.input(p,&nic)!=ERR_OK) pbuf_free(p);
}

static void check(err_t e){if(e!=ERR_OK) et_assert("network setup");}

__attribute__((section(".entry"),noreturn))
void network_main(void){
    uint32_t last;
    heartbeat();
    eth_start();
    rng=(rng^*(volatile uint32_t *)0x01000114u)|1;
    lwip_init();
    if(!netif_add(&nic,NULL,NULL,NULL,NULL,setup,ethernet_input))
        et_assert("netif");
    netif_set_default(&nic);
    netif_set_up(&nic);
    mdns_resp_init();
    check(mdns_resp_add_netif(&nic,HOST));
    if(mdns_resp_add_service(&nic,"EutherTone","_http",DNSSD_PROTO_TCP,80,NULL,NULL)<0)
        et_assert("mdns");
    http_init();
    last=sys_now()-500;
    for(;;){
        uint32_t now=sys_now();
        if(now-last>=500){
            last=now;
            heartbeat();
            eth_update();
        }
        if(eth.active && !netif_is_link_up(&nic)){
            netif_set_link_up(&nic);
            check(dhcp_start(&nic));
        }else if(!eth.active && netif_is_link_up(&nic)){
            netif_set_link_down(&nic);
            dhcp_release_and_stop(&nic);
            netif_set_addr(&nic,NULL,NULL,NULL);
        }
        receive();
        sys_check_timeouts();
    }
}
