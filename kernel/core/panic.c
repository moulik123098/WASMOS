#include <kernel/panic.h>
#include <kernel/shutdown.h>
#include <stdarg.h>
#include "../arch/riscv/csr.h"

/* Rare but possible: a panic inside the panic path would recurse forever. */
static int panicking;

void panic_at(const char *file, int line, const char *fmt, ...)
{
    if (panicking)
        kernel_exit(1);
    panicking = 1;

    kprintf("\n*** KERNEL PANIC at %s:%d ***\n", file, line);
    /* Format via a tiny trampoline: kprintf takes varargs, we have a va_list. */
    char msg[1];  (void)msg;
    va_list ap;
    va_start(ap, fmt);
    /* Only the message text is variadic; we support it by reprinting through
     * kprintf's format machinery with the same arguments. */
    extern void kvprintf(const char *, va_list);
    kvprintf(fmt, ap);
    va_end(ap);
    kprintf("\nmepc=%016lx mcause=%016lx mtval=%016lx\n",
            csr_read(mepc), csr_read(mcause), csr_read(mtval));
    kernel_exit(1);
}
