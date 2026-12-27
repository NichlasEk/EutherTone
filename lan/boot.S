/* The loader already set DDR, OCM bank 0 as code, and reset I-cache.
 * Run in flash. Keep the game and port offline until all copy checks pass. */
.section .entry,"ax",@progbits
.global start
start:
    moveai sp,#%hi(0x40970000)
    call a5,prepare
    cmpi d0,#0
    jmpeq.f .Lfailed
    moveai a0,#%hi(0x01000600)
    movei d0,#8192
.Lflush:
    add.4 d0,#-32,d0
    move.4 (a0),d0
    movei 18(a0),#112
    bset 16(a0),16(a0),#3
    jmpt.t .Ldone
.Ldone:
    btst 16(a0),#0
    jmpeq.f .Ldone
    sub.4 #0,#0,d0
    jmpne.t .Lflush
    moveai a4,#%hi(0x40450000)
    ret a4
.Lfailed:
    jmpt.t .Lfailed
