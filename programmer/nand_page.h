/* H27U2G8F2D, TSOP40A with D3-C8 bridge. Only array reads.
 * Host sets CE low, WP low, RE/WE high and CLE/ALE low.
 * NPAGE <five hex row digits><4 or 8> (64/128 spare bytes).
 */
#include <string.h>
#include "../../system.h"
#define NAND_RE TRISGbits.TRISG1
#define NAND_WE TRISDbits.TRISD6
#define NAND_CLE TRISJbits.TRISJ4
#define NAND_ALE TRISDbits.TRISD7

static void nand_put(unsigned char b)
{
    TRISJbits.TRISJ3 = b & 1;
    TRISJbits.TRISJ2 = (b >> 1) & 1;
    TRISJbits.TRISJ1 = (b >> 2) & 1;
    TRISJbits.TRISJ0 = (b >> 3) & 1;
    TRISEbits.TRISE5 = (b >> 4) & 1;
    TRISEbits.TRISE6 = (b >> 5) & 1;
    TRISEbits.TRISE1 = (b >> 6) & 1;
    TRISBbits.TRISB5 = b >> 7;
    __delay_us(10); /* allow external 10k pull-ups to settle */
    NAND_WE = 0;
    __delay_us(1);
    NAND_WE = 1;
    __delay_us(10);
}

static unsigned char nand_get(void)
{
    unsigned char j, e, b;
    __delay_us(5);
    NAND_RE = 0;
    __delay_us(1);
    j = PORTJ;
    e = PORTE;
    b = PORTB;
    NAND_RE = 1;
    return ((j & 8) >> 3) | ((j & 4) >> 1) | ((j & 2) << 1) |
           ((j & 1) << 3) | ((e & 0x60) >> 1) | ((e & 2) << 5) | ((b & 32) << 2);
}

#ifdef NAND_OD4
#include "nand_od4.h"
#endif

static void nand_page(char *arg)
{
    static const char hex[] = "0123456789ABCDEF";
    unsigned char nibble[5], row[3];
    unsigned int crc = 0xffff, lines, timeout;
    unsigned char i, b, k;
    const char *d;
    char line[65];
#ifdef NAND_OD4
    unsigned char remaining;
    if (!arg || strlen(arg) != 7 || (arg[6] != 'S' && arg[6] != 'B')) goto invalid;
    remaining = arg[6] == 'B' ? 16 : 1;
    if (strtok(NULL," ") ||
#else
    if (!arg || strlen(arg) != 6 || strtok(NULL," ") ||
#endif
        (arg[5] != '4' && arg[5] != '8')) goto invalid;
    for (i = 0; i < 5; i++) {
        d = strchr(hex,arg[i]);
        if (!d) goto invalid;
        nibble[i] = (unsigned char)(d - hex);
    }
    /* Avoid XC8 1.45 narrowing the 17-bit address to a signed int. */
    row[0] = (nibble[3] << 4) | nibble[4];
    row[1] = (nibble[1] << 4) | nibble[2];
    row[2] = nibble[0];
#ifdef NAND_OD4
    if (remaining > 1 && (row[0] & 15)) goto invalid;
    crc_init();
next_row:
#endif
    if (row[2] > 1 || nOE_VPP == 0 || nOE_VDD != 0 ||
        (TRISJ & 31) != 15 || (TRISE & 0x62) != 0x62 || !(TRISB & 32) ||
        (TRISC & 32) || (TRISD & 0xe0) != 0x40 || (TRISG & 3) != 3 ||
        (LATC & 32) || (LATD & 0xe0) || (LATG & 2) ||
        (LATJ & 31) || (LATE & 0x62) || (LATB & 32))
        goto invalid;
    lines = arg[5] == '4' ? 66 : 68;
    /* All output latches remain zero. Only switch direction. */
    NAND_CLE = 1;
    nand_put(0);
    NAND_CLE = 0;
    NAND_ALE = 1;
    nand_put(0);
    nand_put(0);
    nand_put(row[0]);
    nand_put(row[1]);
    nand_put(row[2]);
    NAND_ALE = 0;
    NAND_CLE = 1;
    nand_put(0x30);
    NAND_CLE = 0;
    TRISJ |= 15;
    TRISE |= 0x62;
    TRISBbits.TRISB5 = 1;
    __delay_us(60);
    timeout = 2000;
    while (!PORTGbits.RG0) {
        if (!--timeout) goto invalid;
        __delay_us(1);
    }
#ifdef NAND_OD4
    if (!binary_page(row, lines >> 1)) goto invalid;
    if (--remaining) {
        ++row[0]; /* bursts start at multiples of 16 and cannot carry */
        goto next_row;
    }
#else
    /* Return the actual three transmitted row bytes in wire order. */
    for (i = 0; i < 3; i++) {
        line[2*i] = hex[row[i] >> 4];
        line[2*i+1] = hex[row[i] & 15];
    }
    line[6] = 0;
    com_print(line);
    line[64] = 0;
    while (lines--) {
        for (i = 0; i < 64; i += 2) {
            b = nand_get();
            crc ^= (unsigned int)b << 8;
            for (k = 0; k < 8; k++)
                crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
            line[i] = hex[b >> 4];
            line[i+1] = hex[b & 15];
        }
        com_print(line);
    }
    for (i = 0; i < 4; i++) {
        line[i] = hex[crc >> 12];
        crc <<= 4;
    }
    line[4] = 0;
    com_println(line);
#endif
    return;
invalid:
    com_println("ERROR NAND setup or timeout");
}
