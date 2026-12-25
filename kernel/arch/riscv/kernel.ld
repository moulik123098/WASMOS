/* Linker script: lays the kernel image out in QEMU virt DRAM.
 * DRAM starts at 0x80000000; with -bios none every hart begins executing
 * exactly there, so .text.entry must be first. */
OUTPUT_ARCH(riscv)
ENTRY(_start)

MEMORY {
  RAM (rwx) : ORIGIN = 0x80000000, LENGTH = 128M   /* must match qemu -m */
}

SECTIONS {
  .text : ALIGN(4) {
    __text_start = .;
    KEEP(*(.text.entry))      /* _start first */
    *(.text .text.*)
    __text_end = .;
  } > RAM

  .rodata : ALIGN(16) {
    __rodata_start = .;
    *(.rodata .rodata.*)
    *(.srodata .srodata.*)
    __rodata_end = .;
  } > RAM

  .data : ALIGN(16) {
    __data_start = .;
    *(.data .data.*)
    *(.sdata .sdata.*)
    __data_end = .;
  } > RAM

  .bss : ALIGN(16) {
    __bss_start = .;
    *(.bss .bss.*)
    *(.sbss .sbss.*)
    *(COMMON)
    . = ALIGN(16);
    __bss_end = .;
  } > RAM

  /* Boot stack: 16 KiB. RISC-V stacks grow DOWN, so sp starts at the top. */
  .stack (NOLOAD) : ALIGN(4096) {
    __stack_bottom = .;
    . += 16K;
    __stack_top = .;
  } > RAM

  . = ALIGN(4096);
  __kernel_end = .;           /* everything above is free RAM */
  __ram_end = ORIGIN(RAM) + LENGTH(RAM);

  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.riscv.attributes) }
}
