#ifndef ET_CC_H
#define ET_CC_H
#include <stdint.h>
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define BYTE_ORDER BIG_ENDIAN
#else
#define BYTE_ORDER LITTLE_ENDIAN
#endif
uint32_t et_random(void);
#define LWIP_RAND() et_random()
#define LWIP_PLATFORM_DIAG(args) do { } while(0)
void et_assert(const char *msg) __attribute__((noreturn));
#define LWIP_PLATFORM_ASSERT(x) et_assert(x)
#endif
