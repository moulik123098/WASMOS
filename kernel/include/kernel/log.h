#ifndef KERNEL_LOG_H
#define KERNEL_LOG_H
/* Minimal printf for the kernel. Supports: %c %s %d %u %x %p %% with optional
 * 'l' length modifier and zero-pad width (e.g. %08x, %016lx). */
void kprintf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#endif
