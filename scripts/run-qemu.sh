#!/bin/sh
# Run a kernel ELF on QEMU virt. Extra args are passed to QEMU (e.g. -s -S for gdb).
ELF="$1"; shift
exec qemu-system-riscv64 -machine virt -cpu rv64 -smp 1 -m 128M \
  -nographic -serial mon:stdio -bios none -kernel "$ELF" "$@"
