/* ipOS uses the first 16 MiB. Keep the application and its heap below
 * the private area, with the original high bound as our stack ceiling. */
ENTRY(et_lookup)
stock_find = 0x400866a0;
SECTIONS {
 . = 0x40980000;
 .text : { KEEP(*(.entry)) *(.text*) }
 . = ALIGN(128);
 __text_limit = .;
 .rodata : { *(.rodata*) *(.srodata*) }
 .data : { *(.data*) *(.sdata*) *(.got*) }
 . = ALIGN(4);
 __image_end = .;
 .bss (NOLOAD) : { *(.bss*) *(.sbss*) *(COMMON) }
 . = ALIGN(16);
 _end = .;
 ASSERT(et_lookup == 0x40980000, "lookup entry")
 ASSERT(__image_end <= 0x409ef000, "image overlaps game data in flash")
 ASSERT(_end <= 0x40a60000, "image and BSS overlap heap")
}
