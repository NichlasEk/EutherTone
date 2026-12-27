ENTRY(start_game)
SECTIONS {
 . = 0x40000000;
 .text : { *(.text.start_game) *(.text*) }
 .rodata : { *(.rodata*) *(.srodata*) }
 .data : { *(.data*) *(.sdata*) *(.got*) }
 . = ALIGN(16);
 __bss_start = .;
 .bss (NOLOAD) : { *(.bss*) *(.sbss*) *(COMMON) }
 . = ALIGN(16);
 __bss_end = .;
 _end = .;
 ASSERT(start_game == 0x40000000, "entry point shifted")
 ASSERT(__bss_end <= 0x400f0000, "application overlaps service table")
}
