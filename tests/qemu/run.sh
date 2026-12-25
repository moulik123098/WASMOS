#!/bin/sh
# QEMU integration test for M1: boots the kernel, checks UART output and exit status.
# Evidence class: [Q] bare-metal on QEMU.
ELF=build/kernel.elf
OUT=$(mktemp)
./scripts/run-qemu.sh "$ELF" >"$OUT" 2>&1 &
PID=$!
( sleep 10; kill $PID 2>/dev/null ) & WD=$!
wait $PID; RC=$?
kill $WD 2>/dev/null
fail=0
expect() { grep -q "$1" "$OUT" && echo "PASS: $1" || { echo "FAIL: $1"; fail=1; }; }
expect "WasmOS booting"
expect "bss: zeroed OK"
expect "boot complete"
[ "$RC" -eq 0 ] && echo "PASS: qemu exit status 0" || { echo "FAIL: qemu exit status $RC"; fail=1; }
[ $fail -eq 0 ] || { echo "---- output ----"; cat "$OUT"; }
rm -f "$OUT"
exit $fail
