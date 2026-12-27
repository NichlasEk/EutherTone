/* Straight, top-aligned SO16. WP# stays low. Reuse OD4 USB and CRC buffers.
 * F = push-pull, R = external pull-ups on HOLD#, CS#, MOSI and CLK.
 * Command and address use conservative timing, data uses unrolled clocks. */
#ifndef NAND_SIM
#define SPI_BIT(bit) asm("bsf LATB,7,c"); asm("btfsc PORTC,7,c"); asm("bsf WREG," #bit ",c"); asm("bcf LATB,7,c")
static void spi_fast(void)
{
    asm("movff FSR0L,0850h");
    asm("movff FSR0H,0851h");
    asm("movff FSR1L,0852h");
    asm("movff FSR1H,0853h");
    asm("movff PRODH,0854h");
    asm("movff PRODL,0855h");
    asm("lfsr 0,0800h");
    asm("lfsr 1,0A00h");
    asm("movff 0840h,PRODH");
    asm("movff 0841h,PRODL");
    asm("spibyte:");
    asm("clrf WREG,c");
    SPI_BIT(7); SPI_BIT(6); SPI_BIT(5); SPI_BIT(4);
    SPI_BIT(3); SPI_BIT(2); SPI_BIT(1); SPI_BIT(0);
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
    asm("bra spibyte");
    asm("movff PRODH,0840h");
    asm("movff PRODL,0841h");
    asm("movff 0850h,FSR0L");
    asm("movff 0851h,FSR0H");
    asm("movff 0852h,FSR1L");
    asm("movff 0853h,FSR1H");
    asm("movff 0854h,PRODH");
    asm("movff 0855h,PRODL");
}
#endif

static void spi_tx(unsigned char value, unsigned char resistors)
{
    unsigned char i;
    for (i = 0; i < 8; ++i) {
        if (resistors) TRISBbits.TRISB6 = value >> 7;
        else LATBbits.LATB6 = value >> 7;
        __delay_us(4);
        if (resistors) TRISBbits.TRISB7 = 1;
        else LATBbits.LATB7 = 1;
        __delay_us(4);
        if (resistors) TRISBbits.TRISB7 = 0;
        else LATBbits.LATB7 = 0;
        value <<= 1;
    }
}

static void spi_passive(void)
{
    unsigned char i, j, b, index;
    for (i = 0; i < 64; ++i) {
        b = 0;
        for (j = 0; j < 8; ++j) {
            TRISBbits.TRISB7 = 1;
            __delay_us(4);
            b = (b << 1) | PORTCbits.RC7;
            TRISBbits.TRISB7 = 0;
        }
        chunk[i] = b;
        index = b ^ crc_h;
        crc_h = crc_hi[index] ^ crc_l;
        crc_l = crc_lo[index];
    }
}

/* SBIN Fxxx or Rxxx, 4 KiB per transaction, 000..3FF */
static void spi_block(char *arg)
{
    const char *digits = "0123456789ABCDEF", *digit;
    unsigned int page = 0;
    unsigned char i, r;
    if (!arg || strlen(arg) != 4 || strtok(NULL," ") ||
        (arg[0] != 'F' && arg[0] != 'R')) goto invalid;
    r = arg[0] == 'R';
    for (i = 1; i < 4; ++i) {
        digit = strchr(digits, arg[i]);
        if (!digit) goto invalid;
        page = (page << 4) | (digit - digits);
    }
    if (page >= 1024 || !nOE_VPP || nOE_VDD ||
        (TRISC & 0xF0) != (r ? 0xF0 : 0x90) ||
        (LATC & 0x60) != (r ? 0 : 0x60) ||
        (TRISB & 0xC0) || (LATB & 0xC0) ||
        (TRISJ & 12) != 8 || (LATJ & 4)) goto invalid;
    crc_init();
    crc_h = crc_l = 255;
    if (r) TRISCbits.TRISC6 = 0;
    else LATCbits.LATC6 = 0;
    spi_tx(0x03, r);
    spi_tx(page >> 4, r);
    spi_tx(page << 4, r);
    spi_tx(0, r);
    for (i = 0; i < 64; ++i) {
        if (r) spi_passive();
        else spi_fast();
        if (!send_packet(64)) break;
    }
    if (r) TRISCbits.TRISC6 = 1;
    else LATCbits.LATC6 = 1;
    if (i != 64) goto invalid;
    chunk[0] = page >> 4;
    chunk[1] = page << 4;
    chunk[2] = 0;
    chunk[3] = crc_h;
    chunk[4] = crc_l;
    if (send_packet(5)) return;
invalid:
    com_println("ERROR SPI setup or timeout");
}
