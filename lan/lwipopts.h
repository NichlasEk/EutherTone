#ifndef ET_LWIPOPTS_H
#define ET_LWIPOPTS_H
/* Standalone IPv4 host. This build has exactly one interface and no router. */
#define NO_SYS                       1
#define SYS_LIGHTWEIGHT_PROT         0
#define LWIP_NETCONN                 0
#define LWIP_SOCKET                  0
#define LWIP_SINGLE_NETIF            1
#define LWIP_IPV6                    0
#define LWIP_DHCP                    1
#define LWIP_DHCP_DOES_ACD_CHECK     1
#define LWIP_NETIF_HOSTNAME          1
#define LWIP_NETIF_EXT_STATUS_CALLBACK 1
#define LWIP_NUM_NETIF_CLIENT_DATA   1
#define LWIP_IGMP                    1
#define LWIP_MDNS_RESPONDER          1
#define LWIP_MDNS_SEARCH             0
#define LWIP_DNS                     0
#define LWIP_STATS                   0
#define LWIP_PROVIDE_ERRNO           0
#define IP_FORWARD                   0
#define IP_REASSEMBLY                0
#define IP_FRAG                      0
#define MEM_ALIGNMENT                4
#define MEM_SIZE                     (512 * 1024)
#define MEMP_NUM_SYS_TIMEOUT         32
#define MEMP_NUM_TCP_PCB             12
#define MEMP_NUM_TCP_PCB_LISTEN      1
#define MEMP_NUM_TCP_SEG             128
#define PBUF_POOL_SIZE               32
#define TCP_MSS                      1460
#define TCP_WND                      (8 * TCP_MSS)
#define TCP_SND_BUF                  (16 * TCP_MSS)
#define TCP_QUEUE_OOSEQ              1
#define TCP_OOSEQ_MAX_PBUFS          6
#define TCP_LISTEN_BACKLOG           0
#define LWIP_NETIF_TX_SINGLE_PBUF    1
#define LWIP_CHKSUM_ALGORITHM        2
#endif
