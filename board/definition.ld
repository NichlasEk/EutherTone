et_lookup = 0x40980000;
SECTIONS {
 .handoff 0x3ffc009c : { *(.handoff) }
 .heap 0x4005629c : { *(.heap) }
 .text_lo 0x400772ec : { *(.text_lo) }
 .text_hi 0x400772f4 : { *(.text_hi) }
 .direct 0x40086888 : { *(.direct) }
 .open 0x400868b8 : { *(.open) }
}
