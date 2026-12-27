#ifndef ET_PORT_H
#define ET_PORT_H
#include <stdint.h>
/* GCC 4.4 for Ubicom may split even a volatile 32-bit constant store
 * into two movei halfword stores. Keep device commands indivisible. */
static inline __attribute__((always_inline))
void mmio_write32(volatile uint32_t *reg, uint32_t value){
    __asm__ volatile("move.4 (%0),%1"::"a"(reg),"d"(value):"memory");
}
enum { ET_PACKET=1536, RX_COUNT=32, TX_COUNT=8 };
/* One producer and one consumer for each queue. The port thread runs
 * entirely in OCM, including its stack and the fixed packet buffers. */
struct packet {
    volatile uint32_t size;
    uint32_t data[ET_PACKET/4];
};
struct port {
    volatile uint32_t mode, active, drops, underruns, rx_count, tx_count;
    struct packet rx[RX_COUNT], tx[TX_COUNT];
};
extern struct port eth;
extern const unsigned char et_mac[6];
void eth_start(void);
void eth_update(void);
uint32_t clock_ms(void);
void heartbeat(void);
void http_init(void);
#endif
