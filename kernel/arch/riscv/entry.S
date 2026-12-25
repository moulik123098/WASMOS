# Boot entry. QEMU virt (-bios none) starts every hart in M-mode at 0x80000000
# with a0 = hart id. We have no stack, no zeroed .bss, no C runtime yet.
    .section .text.entry
    .globl _start
_start:
    csrr    t0, mhartid          # which hart (core) am I?
    bnez    t0, park             # only hart 0 boots; others sleep

    la      sp, __stack_top      # stack must exist before any C call
    la      t0, __bss_start      # zero .bss: C assumes statics start at 0
    la      t1, __bss_end
1:  bgeu    t0, t1, 2f
    sd      zero, 0(t0)          # 8 bytes at a time; bss is 16-aligned
    addi    t0, t0, 8
    j       1b
2:  call    kmain
    # kmain must never return; if it does, fall into park.
park:
    wfi                          # wait-for-interrupt: low-power idle
    j       park
