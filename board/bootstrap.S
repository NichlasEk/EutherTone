/* Normal entry from the SRAM archive loader. DDR is initialized and the
 * stock main application is already unpacked at 0x40000000. Preserve the
 * loader's aligned end pointer, both copies, and its SRAM stack. */
.section .entry,"ax",@progbits
.global start
start:
    move.4 -4(sp)++,a5
    move.4 -4(sp)++,d15
    move.4 -4(sp)++,d0
    move.4 -4(sp)++,a6
    call a5,prepare

    /* D-cache flush by index, all four ways. Stage already reset I-cache.
     * None of these DDR instructions has yet been fetched by the core. */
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
    move.4 a6,(sp)4++
    move.4 d0,(sp)4++
    move.4 d15,(sp)4++
    move.4 a5,(sp)4++
    moveai a0,#%hi(0)
    moveai a4,#%hi(0x40000000)
    ret a4
