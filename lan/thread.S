/* Start a second background thread with equal scheduler priority to the
 * main thread. The loader only runs thread zero. No interrupts are needed. */
.text
.global start_port
start_port:
    bclr mt_en,mt_en,#1
    jmpt.f 1f
1:  jmpt.t 1f
1:  jmpt.f 1f
1:  jmpt.t 1f
1:  moveai a3,#%hi(port_main)
    lea.1 d6,%lo(port_main)(a3)
    moveai a3,#%hi(0x3ffec000)
    move.4 d7,a3
    bset d9,#0,#15
    bset d9,d9,#14
    setcsr d9
    jmpt.f 1f
1:  move.4 int_mask0,#0
    move.4 int_mask1,#0
    move.4 sp,d7
    move.4 pc,d6
    setcsr #0
    jmpt.f 1f
1:  bclr mt_hrt,mt_hrt,#1
    bset mt_hpri,mt_hpri,#1
    bset mt_dbg_active_set,#0,#1
    bset mt_active_set,#0,#1
    bset mt_en,mt_en,#1
    ret a5
