/* Binary OD4, PIC18F87J50 / XC8 1.45. No changes to the USB descriptors.
 * Stage one packet while the previous EP2 packet travels to the host.
 * CRC-16/CCITT-FALSE on the data + spare, initial value ffff. */
#ifdef NAND_SIM
#define AT_ADDR(n)
#else
#define AT_ADDR(n) @ n
#endif
static volatile unsigned char crc_hi[256] AT_ADDR(0xa00);
static volatile unsigned char crc_lo[256] AT_ADDR(0xb00);
static volatile unsigned char chunk[64] AT_ADDR(0x800);
static volatile unsigned char crc_h AT_ADDR(0x840);
static volatile unsigned char crc_l AT_ADDR(0x841);
static unsigned char crc_initialized;

static void crc_init(void)
{
    unsigned char i = 0, k;
    unsigned int crc;
    if (crc_initialized) return;
    do {
        crc = (unsigned int)i << 8;
        for (k = 0; k < 8; k++)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
        crc_hi[i] = crc >> 8;
        crc_lo[i] = crc;
    } while (++i);
    crc_initialized = 1;
}

#ifndef NAND_SIM
/* XC8 interrupt prologue saves the three FSRs, PROD and table registers.
 * Preserve caller state too. Keep this scratch allocation outside USB RAM. */
static volatile unsigned char od4_save[9] AT_ADDR(0x850);
static unsigned char *volatile od4_dst AT_ADDR(0x842);
static void fill_packet(void)
{
    asm("movff FSR0L,0850h");
    asm("movff FSR0H,0851h");
    asm("movff FSR1L,0852h");
    asm("movff FSR1H,0853h");
    asm("movff PRODH,0854h");
    asm("movff PRODL,0855h");
    asm("movff TBLPTRL,0856h");
    asm("movff TBLPTRH,0857h");
    asm("movff TABLAT,0858h");
    asm("lfsr 0,0800h");
    asm("lfsr 1,0A00h");
    asm("movff 0840h,PRODH");
    asm("movff 0841h,PRODL");
    asm("od4byte:");
    asm("bcf TRISG,1,c"); /* RE# low. Wait 1 us before the first sample. */
    asm("movlw 4");
    asm("od4wait:");
    asm("decfsz WREG,f,c");
    asm("bra od4wait");
    asm("movff PORTJ,TBLPTRL");
    asm("movff PORTE,TBLPTRH");
    asm("movff PORTB,TABLAT");
    asm("bsf TRISG,1,c"); /* RE# released during packing and CRC */
    asm("clrf WREG,c");
    asm("btfsc TBLPTRL,3,c");
    asm("bsf WREG,0,c");
    asm("btfsc TBLPTRL,2,c");
    asm("bsf WREG,1,c");
    asm("btfsc TBLPTRL,1,c");
    asm("bsf WREG,2,c");
    asm("btfsc TBLPTRL,0,c");
    asm("bsf WREG,3,c");
    asm("btfsc TBLPTRH,5,c");
    asm("bsf WREG,4,c");
    asm("btfsc TBLPTRH,6,c");
    asm("bsf WREG,5,c");
    asm("btfsc TBLPTRH,1,c");
    asm("bsf WREG,6,c");
    asm("btfsc TABLAT,5,c");
    asm("bsf WREG,7,c");
    asm("movwf POSTINC0,c");
    asm("xorwf PRODH,w,c");
    asm("movwf FSR1L,c");
    asm("movf INDF1,w,c");
    asm("xorwf PRODL,w,c");
    asm("movwf PRODH,c");
    asm("bsf FSR1H,0,c");
    asm("movff INDF1,PRODL");
    asm("bcf FSR1H,0,c");
    asm("btfss FSR0L,6,c");
    asm("bra od4byte");
    asm("movff PRODH,0840h");
    asm("movff PRODL,0841h");
    asm("movff 0850h,FSR0L");
    asm("movff 0851h,FSR0H");
    asm("movff 0852h,FSR1L");
    asm("movff 0853h,FSR1H");
    asm("movff 0854h,PRODH");
    asm("movff 0855h,PRODL");
    asm("movff 0856h,TBLPTRL");
    asm("movff 0857h,TBLPTRH");
    asm("movff 0858h,TABLAT");
}
#else
static void fill_packet(void)
{
    unsigned char i, idx;
    for (i = 0; i < 64; i++) {
        chunk[i] = nand_get();
        idx = chunk[i] ^ crc_h;
        crc_h = crc_hi[idx] ^ crc_l;
        crc_l = crc_lo[idx];
    }
}
#endif

static unsigned char send_packet(unsigned char length)
{
    unsigned char *dst;
    unsigned int limit = 60000;
    while (usb_in_endpoint_busy(COM_ENDPOINT))
        if (!--limit) return 0;
    dst = usb_get_in_buffer(COM_ENDPOINT);
#ifndef NAND_SIM
    if (length == 64) {
        /* XC8's generic memcpy tests for program memory for every byte. */
        od4_dst = dst;
        asm("movff FSR0L,0850h");
        asm("movff FSR0H,0851h");
        asm("movff FSR1L,0852h");
        asm("movff FSR1H,0853h");
        asm("lfsr 0,0800h");
        asm("movff 0842h,FSR1L");
        asm("movff 0843h,FSR1H");
        asm("od4copy:");
        asm("movff POSTINC0,POSTINC1");
        asm("movff POSTINC0,POSTINC1");
        asm("movff POSTINC0,POSTINC1");
        asm("movff POSTINC0,POSTINC1");
        asm("movff POSTINC0,POSTINC1");
        asm("movff POSTINC0,POSTINC1");
        asm("movff POSTINC0,POSTINC1");
        asm("movff POSTINC0,POSTINC1");
        asm("btfss FSR0L,6,c");
        asm("bra od4copy");
        asm("movff 0850h,FSR0L");
        asm("movff 0851h,FSR0H");
        asm("movff 0852h,FSR1L");
        asm("movff 0853h,FSR1H");
    } else
#endif
    memcpy(dst, (const unsigned char *)chunk, length);
    usb_send_in_buffer(COM_ENDPOINT, length);
    return 1;
}

static unsigned char binary_page(unsigned char *row, unsigned char packets)
{
    crc_h = crc_l = 255;
    while (packets--) {
        fill_packet();
        if (!send_packet(64)) return 0;
    }
    chunk[0] = row[0];
    chunk[1] = row[1];
    chunk[2] = row[2];
    chunk[3] = crc_h;
    chunk[4] = crc_l;
    return send_packet(5);
}
