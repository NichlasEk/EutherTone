/* One aligned page of an M25P32, never a status write or an erase.
 * SCHK and SPP take 259 hex bytes (address + page) then CRC16 CCITT-FALSE.
 * CRC input includes a command byte: 00 for dry run, 02 for programming.
 * Only sectors 6..63. Sector 0..5 contains the original boot and settings. */
static volatile unsigned char pp_data[256] AT_ADDR(0x900);

static unsigned char pp_byte(unsigned char v)
{
    unsigned char i, got = 0;
    for (i = 0; i < 8; ++i) {
        LATBbits.LATB6 = v >> 7;
        v <<= 1;
        LATBbits.LATB7 = 1;
        got = (got << 1) | PORTCbits.RC7;
        LATBbits.LATB7 = 0;
    }
    LATBbits.LATB6 = 0;
    return got;
}

static unsigned char pp_status(void)
{
    unsigned char s;
    LATCbits.LATC6 = 0;
    pp_byte(5);
    s = pp_byte(0);
    LATCbits.LATC6 = 1;
    return s;
}

static unsigned char pp_digit(unsigned char v)
{
    if (v >= '0' && v <= '9') return v - '0';
    if (v >= 'A' && v <= 'F') return v - 'A' + 10;
    return 0xff;
}

static void spi_program(unsigned char write_page)
{
    char *frame = strtok(NULL, " ");
    unsigned char sector = 0, page = 0, hi, lo, v, idx, id1, id2, id3;
    unsigned int i;
    if (!frame || strtok(NULL," ") || strlen(frame) != 522) goto fail;
    crc_init();
    idx = 255 ^ (write_page ? 2 : 0);
    crc_h = crc_hi[idx] ^ 255;
    crc_l = crc_lo[idx];
    for (i = 0; i < 261; i++) {
        hi = pp_digit(*frame++);
        lo = pp_digit(*frame++);
        if (hi > 15 || lo > 15) goto fail;
        v = (hi << 4) | lo;
        if (i == 0) sector = v;
        else if (i == 1) page = v;
        else if (i == 2) { if (v) goto fail; }
        else if (i < 259) pp_data[i-3] = v;
        else if (v != (i == 259 ? crc_h : crc_l)) goto fail;
        if (i < 259) {
            idx = crc_h ^ v;
            crc_h = crc_hi[idx] ^ crc_l;
            crc_l = crc_lo[idx];
        }
    }
    if (sector < 6 || sector >= 64) goto fail;
    if (!write_page) { com_println("CHECK OK"); return; }
    if (!nOE_VPP || nOE_VDD || (TRISC & 0xF0) != 0x90 ||
        (LATC & 0x60) != 0x60 || (TRISB & 0xC0) || (LATB & 0xC0) ||
        (TRISJ & 12) != 8 || (LATJ & 4)) goto fail;
    LATCbits.LATC6 = 0;
    pp_byte(0x9f);
    id1 = pp_byte(0); id2 = pp_byte(0); id3 = pp_byte(0);
    LATCbits.LATC6 = 1;
    if (id1 != 0x20 || id2 != 0x20 || id3 != 0x16 || pp_status() != 0) goto fail;
    LATCbits.LATC6 = 0;
    pp_byte(0x06);
    LATCbits.LATC6 = 1;
    if (pp_status() != 2) {
        LATCbits.LATC6 = 0;
        pp_byte(0x04);
        LATCbits.LATC6 = 1;
        goto fail;
    }
    LATCbits.LATC6 = 0;
    pp_byte(0x02);
    pp_byte(sector); pp_byte(page); pp_byte(0);
    for (i = 0; i < 256; ++i) pp_byte(pp_data[i]);
    LATCbits.LATC6 = 1;
    for (i = 0; i < 2000; i++) {
        v = pp_status();
        if (v & 1) continue;
        if (v != 0) goto fail;
        com_println("PAGE OK");
        return;
    }
fail:
    com_println("ERROR page");
}
