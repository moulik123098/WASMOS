#include <kernel/log.h>
#include <kernel/uart.h>
#include <stdarg.h>

/* Print v in the given base, left-padded with '0' to at least `width` digits. */
static void put_num(unsigned long v, unsigned base, int width)
{
    char buf[24];
    int n = 0;
    do {
        buf[n++] = "0123456789abcdef"[v % base];
        v /= base;
    } while (v);
    for (int i = n; i < width; i++)
        uart_putc('0');
    while (n)
        uart_putc(buf[--n]);
}

void kvprintf(const char *fmt, va_list ap)
{
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            if (*fmt == '\n')
                uart_putc('\r');
            uart_putc(*fmt);
            continue;
        }
        fmt++;
        int width = 0, is_long = 0;
        if (*fmt == '0')
            fmt++;                       /* zero-pad is the only pad we support */
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + (*fmt++ - '0');
        if (*fmt == 'l') { is_long = 1; fmt++; }
        switch (*fmt) {
        case 'c': uart_putc((char)va_arg(ap, int)); break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            uart_puts(s ? s : "(null)");
            break;
        }
        case 'd': {
            long v = is_long ? va_arg(ap, long) : va_arg(ap, int);
            if (v < 0) { uart_putc('-'); put_num(0UL - (unsigned long)v, 10, width); }
            else put_num((unsigned long)v, 10, width);
            break;
        }
        case 'u': put_num(is_long ? va_arg(ap, unsigned long) : va_arg(ap, unsigned), 10, width); break;
        case 'x': put_num(is_long ? va_arg(ap, unsigned long) : va_arg(ap, unsigned), 16, width); break;
        case 'p': uart_puts("0x"); put_num((unsigned long)va_arg(ap, void *), 16, 16); break;
        case '%': uart_putc('%'); break;
        default:  uart_putc('%'); uart_putc(*fmt); break; /* unknown: show it */
        }
        if (!*fmt)
            break;
    }
}

void kprintf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    kvprintf(fmt, ap);
    va_end(ap);
}
