#ifndef KERNEL_TRAP_H
#define KERNEL_TRAP_H
/* Register snapshot pushed by trap.S. Layout MUST match trap.S offsets
 * (x[i] at byte i*8; x[0] slot is unused so indices equal register numbers). */
struct trapframe {
    unsigned long x[32];
    unsigned long mepc, mcause, mtval, mstatus;
};
_Static_assert(sizeof(struct trapframe) == 288, "trap.S assumes 288-byte frame");

void trap_init(void);                       /* install mtvec */
void trap_handler(struct trapframe *tf);    /* called from trap.S */

/* Test hook: declare that the next exception with this cause is expected.
 * The handler records it, skips the faulting instruction and continues.
 * Any other exception still panics. */
void trap_expect(unsigned long cause);
int  trap_expect_hit(unsigned long *mtval, unsigned long *mepc);
#endif
