/* CLINT timer. mtime is a free-running 64-bit counter; when mtime >= mtimecmp
 * the hart takes a machine timer interrupt (if MTIE and MIE are set). */
#include <kernel/timer.h>
#include "csr.h"

#define CLINT_BASE     0x02000000UL
#define CLINT_MTIME    (*(volatile unsigned long *)(CLINT_BASE + 0xBFF8))
#define CLINT_MTIMECMP (*(volatile unsigned long *)(CLINT_BASE + 0x4000)) /* hart 0 */

static volatile unsigned long ticks;
static unsigned long period;

unsigned long timer_now(void) { return CLINT_MTIME; }
unsigned long timer_ticks(void) { return ticks; }

void timer_start_periodic(unsigned long interval)
{
    period = interval;
    ticks = 0;
    CLINT_MTIMECMP = CLINT_MTIME + interval;
    csr_set(mie, MIE_MTIE);
    csr_set(mstatus, MSTATUS_MIE);
}

void timer_stop(void)
{
    __asm__ volatile("csrc mie, %0" :: "r"(MIE_MTIE));
}

void timer_on_interrupt(void)
{
    ticks++;
    /* Advance from the previous deadline, not from "now", so handler latency
     * does not accumulate as drift. Writing mtimecmp also clears the pending bit. */
    CLINT_MTIMECMP += period;
}
