#ifndef KERNEL_SHUTDOWN_H
#define KERNEL_SHUTDOWN_H
/* Power off QEMU via the sifive_test device. code 0 => QEMU exit status 0,
 * non-zero => exit status 1 (failure). Never returns. */
void kernel_exit(int code) __attribute__((noreturn));
#endif
