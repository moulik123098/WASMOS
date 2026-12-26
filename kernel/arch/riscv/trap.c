#include <kernel/trap.h>
#include <kernel/timer.h>
#include <kernel/panic.h>
#include "csr.h"

extern void trap_entry(void);

static volatile unsigned long expected_cause;
static volatile int expecting, expect_hit;
static volatile unsigned long hit_mtval, hit_mepc;

void trap_init(void)
{
    csr_write(mtvec, (unsigned long)trap_entry);  /* low 2 bits 0 = direct mode */
}

void trap_expect(unsigned long cause)
{
    expected_cause = cause;
    expect_hit = 0;
    expecting = 1;
}

int trap_expect_hit(unsigned long *mtval, unsigned long *mepc)
{
    expecting = 0;
    if (mtval) *mtval = hit_mtval;
    if (mepc)  *mepc = hit_mepc;
    return expect_hit;
}

/* RISC-V instructions are 16 bit (compressed, low bits != 0b11) or 32 bit. */
static unsigned long insn_length(unsigned long pc)
{
    return (*(volatile unsigned short *)pc & 3) == 3 ? 4 : 2;
}

void trap_handler(struct trapframe *tf)
{
    if (tf->mcause & MCAUSE_INTERRUPT) {
        if ((tf->mcause & ~MCAUSE_INTERRUPT) == CAUSE_MTIMER) {
            timer_on_interrupt();
            return;
        }
        panic("unexpected interrupt, mcause=%lx", tf->mcause);
    }

    if (expecting && tf->mcause == expected_cause) {
        hit_mtval = tf->mtval;
        hit_mepc = tf->mepc;
        expect_hit = 1;
        tf->mepc += insn_length(tf->mepc);   /* resume after the faulting insn */
        return;
    }
    if (tf->mcause == CAUSE_BREAKPOINT) {    /* ebreak: just step over it */
        tf->mepc += insn_length(tf->mepc);
        return;
    }
    panic("unhandled exception: mcause=%lu mepc=%lx mtval=%lx",
          tf->mcause, tf->mepc, tf->mtval);
}
