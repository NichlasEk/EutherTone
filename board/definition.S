/* Generate the native instructions at their link addresses with binutils. */
.section .handoff,"ax",@progbits
moveai a4,#%hi(0x60190000)
.section .heap,"ax",@progbits
moveai a4,#%hi(0x40980000)
.section .text_lo,"ax",@progbits
moveai a3,#%hi(0x40980000)
.section .text_hi,"ax",@progbits
moveai a3,#%hi(last_block)
lea.4 a5,128(a3)
.section .direct,"ax",@progbits
call a5,et_lookup
.section .open,"ax",@progbits
call a5,et_lookup
