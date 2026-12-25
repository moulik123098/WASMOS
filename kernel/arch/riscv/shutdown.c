#include <kernel/shutdown.h>

#define TEST_FINISHER 0x100000UL
#define FINISHER_PASS 0x5555u
#define FINISHER_FAIL 0x3333u  /* upper 16 bits carry the exit code */

void kernel_exit(int code)
{
    volatile unsigned int *f = (volatile unsigned int *)TEST_FINISHER;
    *f = code == 0 ? FINISHER_PASS : (((unsigned)code << 16) | FINISHER_FAIL);
    for (;;)
        __asm__ volatile("wfi");
}
