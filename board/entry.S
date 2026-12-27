/* The stock ipOS compiler expects zero in a0 and preserves a1,a2,a6.
 * Use only our own stack for the services and the game. Calls which do
 * not claim an EutherTone resource continue through the usual VFS. */
.section .entry,"ax",@progbits
.global et_lookup
et_lookup:
    move.4 -4(sp)++,a5
    move.4 -4(sp)++,d0
    move.4 -4(sp)++,a0
    move.4 -4(sp)++,a1
    move.4 -4(sp)++,a2
    move.4 -4(sp)++,a6
    moveai a4,#%hi(et_busy)
    lea.1 a4,%lo(et_busy)(a4)
    bset (a4),(a4),#0
    jmpne.f .Lstock
    move.4 a3,sp
    moveai sp,#%hi(0x40ffff80)
    move.4 -8(sp)++,a3
    call a5,et_route
    move.4 sp,(sp)
    moveai a4,#%hi(et_busy)
    lea.1 a4,%lo(et_busy)(a4)
    bclr (a4),(a4),#0
    sub.4 #0,#0,d0
    jmpeq.f .Lstock
    move.4 a6,(sp)4++
    move.4 a2,(sp)4++
    move.4 a1,(sp)4++
    move.4 a0,(sp)4++
    lea.4 sp,4(sp)
    ret (sp)4++
.Lstock:
    move.4 a6,(sp)4++
    move.4 a2,(sp)4++
    move.4 a1,(sp)4++
    move.4 a0,(sp)4++
    move.4 d0,(sp)4++
    call a5,stock_find
    ret (sp)4++
