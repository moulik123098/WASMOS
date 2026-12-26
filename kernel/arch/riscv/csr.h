#ifndef ARCH_CSR_H
#define ARCH_CSR_H
/* Read a control/status register by name, e.g. csr_read(mcause). */
#define csr_read(name) ({ unsigned long _v; \
    __asm__ volatile("csrr %0, " #name : "=r"(_v)); _v; })
#endif
