#!/bin/sh
# QEMU integration tests ([Q] = bare-metal kernel on QEMU virt).
# case <elf> <expected qemu exit status> <pattern>...
fail=0
run_case() {
  elf=$1; want=$2; shift 2
  out=$(mktemp)
  ./scripts/run-qemu.sh "$elf" >"$out" 2>&1 </dev/null &
  pid=$!
  ( sleep 15; kill $pid 2>/dev/null ) 2>/dev/null & wd=$!
  wait $pid; rc=$?
  kill $wd 2>/dev/null; wait $wd 2>/dev/null
  echo "== $elf"
  [ "$rc" -eq "$want" ] && echo "PASS: exit status $want" || { echo "FAIL: exit status $rc (want $want)"; fail=1; }
  for pat in "$@"; do
    grep -q -- "$pat" "$out" && echo "PASS: $pat" || { echo "FAIL: $pat"; fail=1; }
  done
  [ $fail -eq 0 ] || cat "$out"
  rm -f "$out"
}
run_case build/kernel.elf 0 "WasmOS booting" "bss: zeroed OK" \
  "kprintf test: -42 42 beef 123456789abc str Z 0x0000000080005000|00042|%" "boot complete"
run_case build-panic/kernel.elf 1 "KERNEL PANIC at kernel/core/main.c" \
  "assertion failed: 1 + 1 == 3" "mcause="
run_case build-pmm/kernel.elf 0 "0 failures" "selftest pmm"
run_case build-trap/kernel.elf 0 "0 failures" "selftest trap" "timer:"
exit $fail
