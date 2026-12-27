/* Freestanding payload codec. Caller provides UDP, buffer and 320x200 pixels.
 * A frame has 50 strips of four scanlines, followed by no implicit padding.
 * Input always describes the full current button state. */
typedef unsigned char u8;
typedef unsigned int u32;

unsigned tone_strip(u8 *out, const u8 *pixels, u32 frame, unsigned strip)
{
    unsigned i;
    if (strip >= 50) return 0;
    out[0]='E'; out[1]='T'; out[2]='V'; out[3]=1;
    out[4]=frame >> 24; out[5]=frame >> 16;
    out[6]=frame >> 8; out[7]=frame;
    out[8]=strip; out[9]=50;
    pixels += strip * 1280;
    for (i=0;i<1280;i++) out[10+i]=pixels[i];
    return 1290;
}

/* Return -1 on stale, duplicate or malformed input. Initialize last to 0.
 * A new session starts at sequence 1. Release keys on timeout in caller. */
int tone_input(const u8 *p, unsigned len, u32 *last)
{
    u32 seq;
    if (len!=10 || p[0]!='E' || p[1]!='T' || p[2]!='I' || p[3]!=1) return -1;
    seq=((u32)p[4]<<24) | ((u32)p[5]<<16) | ((u32)p[6]<<8) | p[7];
    if (seq==*last || (seq-*last)>=0x80000000u) return -1;
    *last=seq;
    return (p[8]<<8) | p[9];
}

/* Key numbers 1..9, board bits in row-major order. */
unsigned tone_switch(unsigned board, unsigned key)
{
    unsigned bit;
    if (key<1 || key>9 || board>=511) return board;
    bit=1u<<(key-1);
    return (board ^ bit ^ (bit<<3) ^ (bit>>3)
            ^ ((bit & 0x0dbu)<<1) ^ ((bit & 0x1b6u)>>1)) & 511;
}

/* Pulse impact: input is remaining armor, range in quarter tiles,
 * and aim error as percent of the projected target radius.
 * Reply packs points, damage and remaining armor in three bytes. */
unsigned tone_hit(unsigned hp, unsigned range, unsigned error)
{
    unsigned damage=1;
    if (hp==0 || hp>9 || error>100 || range>128) return 0;
    if (range<=16) ++damage;
    if (error<=38) ++damage;
    if (damage>=hp) return (100u<<16) | (hp<<8);
    return (10u<<16) | (damage<<8) | (hp-damage);
}
