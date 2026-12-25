#include <kernel/uart.h>
#include <kernel/shutdown.h>

extern char __text_start[], __text_end[], __rodata_start[], __rodata_end[],
            __data_start[], __data_end[], __bss_start[], __bss_end[],
            __stack_bottom[], __stack_top[], __kernel_end[], __ram_end[];

static void print_range(const char *name, char *lo, char *hi)
{
    uart_puts(name);
    uart_puts(" ");
    uart_put_hex((unsigned long)lo);
    uart_puts(" - ");
    uart_put_hex((unsigned long)hi);
    uart_puts("\n");
}

/* Lives in .bss: boot code must have zeroed it, else this prints "BAD". */
static volatile unsigned long bss_canary; /* volatile: else the compiler folds it to 0 */

void kmain(void)
{
    uart_init();
    uart_puts("WasmOS booting\n");
    print_range("text   ", __text_start, __text_end);
    print_range("rodata ", __rodata_start, __rodata_end);
    print_range("data   ", __data_start, __data_end);
    print_range("bss    ", __bss_start, __bss_end);
    print_range("stack  ", __stack_bottom, __stack_top);
    print_range("free   ", __kernel_end, __ram_end);
    uart_puts(bss_canary == 0 ? "bss: zeroed OK\n" : "bss: BAD\n");
    uart_puts("boot complete\n");
    kernel_exit(0);
}
