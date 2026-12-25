#!/bin/sh
# Verifies that every tool needed for Phase 1 is present and that the
# compiler can really emit RISC-V code. Exit status 0 = environment OK.
LLVM_BIN="${LLVM_BIN:-/opt/homebrew/opt/llvm/bin}"
fail=0
check() { # name path
  if [ -x "$2" ] || command -v "$2" >/dev/null 2>&1; then
    printf 'ok       %-22s %s\n' "$1" "$2"
  else
    printf 'MISSING  %-22s %s\n' "$1" "$2"; fail=1
  fi
}
check clang           "$LLVM_BIN/clang"
check ld.lld          "${LLD:-/opt/homebrew/bin/ld.lld}"
check llvm-objdump    "$LLVM_BIN/llvm-objdump"
check qemu-riscv64    qemu-system-riscv64
check make            make
check gdb             gdb

tmp=$(mktemp -d)
printf 'int f(int a){return a+1;}\n' > "$tmp/t.c"
if "$LLVM_BIN/clang" --target=riscv64-unknown-elf -march=rv64imac -mabi=lp64 \
     -ffreestanding -c "$tmp/t.c" -o "$tmp/t.o" 2>/dev/null; then
  echo "ok       riscv64 codegen        (clang emitted $tmp/t.o)"
else
  echo "FAILED   riscv64 codegen"; fail=1
fi
rm -rf "$tmp"
exit $fail
