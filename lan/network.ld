ENTRY(network_main)
SECTIONS {
 . = 0x40450000;
 .text : { KEEP(*(.entry)) *(.text*) }
 .rodata : { *(.rodata*) *(.srodata*) }
 .data : { *(.data*) *(.sdata*) *(.got*) }
 . = ALIGN(4);
 __image_end = .;
 .bss (NOLOAD) : { *(.bss*) *(.sbss*) *(COMMON) }
 . = ALIGN(16);
 __bss_end = .;
 .port 0x3ffc4000 : AT(__image_end) { *(.port) }
 .buffers 0x3ffd0000 (NOLOAD) : { *(.buffers) }
 ASSERT(network_main == 0x40450000, "main entry")
 ASSERT(__bss_end <= 0x40800000, "network overlaps stack")
 ASSERT(SIZEOF(.port) > 0 && SIZEOF(.port) <= 0x4000, "OCM program bank")
 ASSERT(SIZEOF(.buffers) <= 0x10000, "OCM buffers")
}
