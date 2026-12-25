#ifndef KERNEL_UART_H
#define KERNEL_UART_H
void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *s);
void uart_put_hex(unsigned long v);   /* prints 0x%016lx */
#endif
