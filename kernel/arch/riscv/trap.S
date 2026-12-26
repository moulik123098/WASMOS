# Machine-mode trap entry. The CPU jumps here (mtvec) on any exception or
# interrupt, having already: saved the PC in mepc, the cause in mcause,
# cleared mstatus.MIE (interrupts off), and kept the old MIE in MPIE.
# We run on the interrupted code's stack (kernel-only, no privilege change).
    .section .text
    .balign 4
    .globl trap_entry
trap_entry:
    addi    sp, sp, -288            # struct trapframe
    .irp n,1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    sd      x\n, \n*8(sp)
    .endr
    addi    t0, sp, 288             # original sp, before our frame
    sd      t0, 16(sp)
    csrr    t0, mepc
    sd      t0, 256(sp)
    csrr    t0, mcause
    sd      t0, 264(sp)
    csrr    t0, mtval
    sd      t0, 272(sp)
    csrr    t0, mstatus
    sd      t0, 280(sp)

    mv      a0, sp                  # arg: struct trapframe *
    call    trap_handler

    ld      t0, 256(sp)             # handler may have changed mepc (skip insn)
    csrw    mepc, t0
    .irp n,1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    ld      x\n, \n*8(sp)
    .endr
    addi    sp, sp, 288
    mret                            # pc <- mepc, MIE <- MPIE
