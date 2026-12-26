/* Bare-metal trap/timer tests (QEMU only; there is no host equivalent). */
#include <kernel/trap.h>
#include <kernel/timer.h>
#include <kernel/log.h>
#include "../common/test.h"
#include "../../kernel/arch/riscv/csr.h"

static void test_ebreak_resumes(void)
{
    __asm__ volatile("ebreak");
    CHECK(1);                       /* reached only if mepc was advanced */
}

static void test_illegal_instruction(void)
{
    unsigned long mtval, mepc;
    trap_expect(CAUSE_ILLEGAL_INSN);
    __asm__ volatile(".word 0xffffffff");     /* all-ones is architecturally illegal */
    CHECK(trap_expect_hit(&mtval, &mepc) == 1);
    CHECK(mtval == 0xffffffffUL);             /* QEMU reports the instruction bits */
    CHECK(mepc >= 0x80000000UL);
}

static void test_load_access_fault(void)
{
    unsigned long mtval, v;
    trap_expect(CAUSE_LOAD_ACCESS);
    __asm__ volatile("ld %0, 0(%1)" : "=r"(v) : "r"(0UL));  /* address 0: no device */
    CHECK(trap_expect_hit(&mtval, 0) == 1);
    CHECK(mtval == 0);
}

static void test_registers_preserved(void)
{
    /* A trap in the middle must not clobber callee/caller registers. */
    register unsigned long s1 __asm__("s1") = 0x1111;
    register unsigned long t3 __asm__("t3") = 0x2222;
    register unsigned long a5 __asm__("a5") = 0x3333;
    __asm__ volatile("ebreak" : "+r"(s1), "+r"(t3), "+r"(a5));
    CHECK(s1 == 0x1111 && t3 == 0x2222 && a5 == 0x3333);
}

static void test_timer(void)
{
    const unsigned long interval = TIMER_FREQ_HZ / 100;   /* 10 ms */
    unsigned long t0 = timer_now();
    timer_start_periodic(interval);
    while (timer_ticks() < 5)
        __asm__ volatile("wfi");
    timer_stop();
    unsigned long elapsed = timer_now() - t0;
    CHECK(timer_ticks() >= 5);
    CHECK(elapsed >= 4 * interval);        /* time really passed (5 deadlines, start offset) */
    kprintf("timer: %lu ticks, mtime delta %lu (expected ~%lu)\n",
            timer_ticks(), elapsed, 5 * interval);
    /* After stop, no further interrupts: ticks must stay put. */
    unsigned long before = timer_ticks();
    for (volatile int i = 0; i < 2000000; i++) ;
    CHECK(timer_ticks() == before);
}

void trap_run_tests(void)
{
    trap_init();
    kprintf("trap: ebreak\n");            test_ebreak_resumes();
    kprintf("trap: illegal insn\n");      test_illegal_instruction();
    kprintf("trap: load access fault\n"); test_load_access_fault();
    kprintf("trap: registers\n");         test_registers_preserved();
    kprintf("trap: timer\n");             test_timer();
}
