/* ns16550a UART on QEMU virt, polled transmit. */
#include <kernel/uart.h>

#define UART_BASE 0x10000000UL
#define UART_THR  0   /* transmit holding register (write) */
#define UART_IER  1   /* interrupt enable */
#define UART_LSR  5   /* line status */
#define LSR_THRE  (1u << 5) /* transmitter holding register empty */

/* volatile: every access is a real device access, never cached/elided. */
static inline volatile unsigned char *reg(int off)
{
    return (volatile unsigned char *)(UART_BASE + off);
}

void uart_init(void)
{
    /* QEMU's model needs no baud setup; just keep interrupts off (polling). */
    *reg(UART_IER) = 0;
}

void uart_putc(char c)
{
    while (!(*reg(UART_LSR) & LSR_THRE))
        ;
    *reg(UART_THR) = (unsigned char)c;
}

void uart_puts(const char *s)
{
    for (; *s; s++) {
        if (*s == '\n')
            uart_putc('\r');
        uart_putc(*s);
    }
}

void uart_put_hex(unsigned long v)
{
    uart_puts("0x");
    for (int shift = 60; shift >= 0; shift -= 4)
        uart_putc("0123456789abcdef"[(v >> shift) & 0xf]);
}
