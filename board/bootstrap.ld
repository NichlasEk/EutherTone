ENTRY(start)
SECTIONS {
 . = 0x60190000;
 .text : { KEEP(*(.entry)) *(.text*) *(.rodata*) *(.srodata*) }
 .data : { *(.data*) *(.sdata*) *(.bss*) *(.sbss*) *(COMMON) }
 ASSERT(start == 0x60190000, "bad bootstrap start")
 ASSERT(SIZEOF(.text) <= 4096, "bootstrap too large")
 ASSERT(SIZEOF(.data) == 0, "writable object in flash stage")
}
