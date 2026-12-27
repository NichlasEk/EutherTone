/* Lab service "present". Descriptor words are big endian in target RAM.
 * The two backing buffers are valid only until the service returns. */
enum {
    ET_PIXELS, ET_PALETTE, ET_EPISODE, ET_MAP, ET_TICS,
    ET_AMMO, ET_X, ET_Y, ET_ANGLE, ET_FIELDS
};
