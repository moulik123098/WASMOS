#ifndef KERNEL_PANIC_H
#define KERNEL_PANIC_H
#include <kernel/log.h>

/* Print message + CSR snapshot, then exit QEMU with status 1. Never returns. */
void panic_at(const char *file, int line, const char *fmt, ...)
    __attribute__((noreturn, format(printf, 3, 4)));

#define panic(...)  panic_at(__FILE__, __LINE__, __VA_ARGS__)

/* KASSERT stays enabled in all builds: this kernel is a security boundary,
 * so invariant violations must stop the system, not be compiled away. */
#define KASSERT(cond) \
    do { if (!(cond)) panic("assertion failed: %s", #cond); } while (0)
#endif
