#include <kernel/panic.h>
#include <kernel/shutdown.h>
#include "../arch/riscv/csr.h"

/* A panic inside the panic path would recurse forever; bail out instead. */
static int panicking;

void panic_at(const char *file, int line, const char *fmt, ...)
{
    if (panicking)
        kernel_exit(1);
    panicking = 1;

    kprintf("\n*** KERNEL PANIC at %s:%d ***\n", file, line);
    va_list ap;
    va_start(ap, fmt);
    kvprintf(fmt, ap);
    va_end(ap);
    kprintf("\nmepc=%016lx mcause=%016lx mtval=%016lx\n",
            csr_read(mepc), csr_read(mcause), csr_read(mtval));
    kernel_exit(1);
}
