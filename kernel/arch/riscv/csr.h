#ifndef ARCH_CSR_H
#define ARCH_CSR_H
/* Read a control/status register by name, e.g. csr_read(mcause). */
#define csr_read(name) ({ unsigned long _v; \
    __asm__ volatile("csrr %0, " #name : "=r"(_v)); _v; })
#define csr_write(name, val) \
    __asm__ volatile("csrw " #name ", %0" :: "r"((unsigned long)(val)))
#define csr_set(name, mask) \
    __asm__ volatile("csrs " #name ", %0" :: "r"((unsigned long)(mask)))

#define MSTATUS_MIE (1UL << 3)   /* global machine interrupt enable */
#define MIE_MTIE    (1UL << 7)   /* machine timer interrupt enable  */
#define MCAUSE_INTERRUPT (1UL << 63)
#define CAUSE_ILLEGAL_INSN   2
#define CAUSE_BREAKPOINT     3
#define CAUSE_LOAD_MISALIGN  4
#define CAUSE_LOAD_ACCESS    5
#define CAUSE_MTIMER         7   /* with the interrupt bit set */
#endif
