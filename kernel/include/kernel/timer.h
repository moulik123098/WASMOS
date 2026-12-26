#ifndef KERNEL_TIMER_H
#define KERNEL_TIMER_H
#define TIMER_FREQ_HZ 10000000UL   /* QEMU virt mtime frequency (verified in M2.3 test) */
unsigned long timer_now(void);                 /* raw mtime counter */
void timer_start_periodic(unsigned long interval);   /* ticks of mtime */
void timer_stop(void);
unsigned long timer_ticks(void);               /* interrupts handled so far */
void timer_on_interrupt(void);                 /* called by trap_handler */
#endif
