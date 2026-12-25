# Roadmap

Rule: a milestone is *done* only when its tests pass and the output is pasted in
`docs/PROGRESS.md` (created at M1.1). Test kinds: **[H]** host unit, **[Q]** QEMU integration.
Only [Q] results count as bare-metal evidence.

```mermaid
flowchart LR
  M11[M1.1 env] --> M12[M1.2 boot+UART] --> M13[M1.3 linker/layout]
  M13 --> M21[M2.1 panic+asserts] --> M22[M2.2 bump alloc] --> M23[M2.3 traps+timer]
  M23 --> M31[M3.1 libc+platform skeleton] --> M32[M3.2 WAMR builds]
  M32 --> M33[M3.3 run Wasm] --> M34[M3.4 boundary tests]
  M34 --> M35[M3.5 Sv39 spike]
  M34 --> M41[M4.1 buffers+caps]
  M41 --> M42[M4.2 copy IPC] --> M43[M4.3 zero-copy A] --> M44[M4.4 negative tests]
  M35 --> M45[M4.5 zero-copy B, if spike ok]
  M44 --> M51[M5.1 multi-module] --> M52[M5.2 scheduler] --> M61[M6 bench]
  M45 --> M61
  M61 --> M7[M7 finalize]
```

---
## Phase 1 — Environment and bare-metal foundation

### M1.1 Environment
- **Objective:** reproducible tool setup. **Concepts:** cross-compilation, target triples.
- **Files:** `scripts/setup-macos.sh`, `scripts/check-env.sh`, `README.md` stub, `Makefile` skeleton.
- **Steps:** `brew install qemu` (you run); check script prints versions of clang/lld/qemu/gdb; confirm `clang --target=riscv64-unknown-elf -c` works.
- **Expected:** `make check-env` prints all-OK. **Tests:** script exit code. **Done:** clean run on your machine.
- **Problems:** Apple clang lacks RISC-V — must use Homebrew LLVM path (`/opt/homebrew/opt/llvm/bin`).

### M1.2 Boot and UART
- **Objective:** print `WasmOS booting` from M-mode. **Concepts:** reset state, `mhartid`, MMIO, ns16550 LSR.
- **Files:** `kernel/arch/riscv/{entry.S,kernel.ld,uart.c}`, `kernel/core/main.c`, `Makefile`, `scripts/run-qemu.sh`.
- **Steps:** entry asm (park harts, set sp, zero bss) → `kmain` → `uart_putc/puts`.
- **Expected:** banner in terminal. **Tests [Q]:** `tests/qemu/run.sh` greps banner with timeout.
- **Done:** test passes; `readelf`/`objdump` show `_start` at `0x80000000`.
- **Problems:** wrong load address, no output (UART base/ -nographic -serial), stack not aligned (16B), `-mcmodel=medany`.

### M1.3 Linker symbols, layout, clean exit
- **Objective:** export section symbols; print memory map; exit QEMU programmatically.
- **Files:** `kernel.ld`, `kernel/arch/riscv/shutdown.c`.
- **Expected:** printed `text/rodata/data/bss/stack/heap` ranges. **Tests [Q]:** layout invariants (ordered, aligned, bss zeroed canary); QEMU exits with status 0/1.
- **Done:** tests runnable via `make test-qemu`; first Git commit tagged `m1`.
- **Problems:** `.bss` not zeroed (static canary catches it), sifive_test address.

## Phase 2 — Kernel fundamentals

### M2.1 Panic, assert, log
- **Files:** `kernel/core/{panic.c,log.c}`, `kernel/include/kernel/{assert.h,log.h}`.
- **Expected:** `KASSERT(false)` prints file:line, halts with failure exit. **Tests [Q]:** deliberate-panic test expects failure code + message.

### M2.2 Bump allocator [H]+[Q]
- **Concepts:** alignment arithmetic, integer overflow, ownership regions.
- **Files:** `kernel/core/pmm.c`, `kernel/include/kernel/pmm.h`, `tests/host/test_pmm.c`.
- **Tests:** alignment 1..4096, zero size, size overflow (`SIZE_MAX`), exhaustion, non-power-of-two alignment rejected, stats correctness, region table; run under ASan/UBSan [H]; same cases as a QEMU self-test [Q].
- **Done:** both suites green; `pmm` has no hardware dependency.

### M2.3 Traps and timer
- **Concepts:** `mtvec`, `mcause`, context save, `mret`, CLINT `mtimecmp`.
- **Files:** `kernel/arch/riscv/{trap.S,trap.c,csr.h,timer.c}`.
- **Tests [Q]:** deliberate illegal instruction and misaligned load are caught and reported (mepc/mcause correct); N timer ticks counted; `ebreak` resumes.
- **Problems:** register save area/stack, `mepc` advance, MIE/MTIE enable order.

## Phase 3 — WAMR integration

### M3.1 Libc shim and platform skeleton
- **Files:** `runtime/libc/*`, `runtime/platform/wasmos/*`. **Tests:** [H] libc functions vs host libc (fuzz-ish); [Q] self-test.
### M3.2 WAMR compiles and links
- **Objective:** pinned WAMR (submodule), interpreter-only config, links into kernel image with zero unresolved symbols. **Expected:** link succeeds; map file shows size. **Done:** `wasm_runtime_full_init` returns true in QEMU with pool allocator.
- **Problems (R1–R4):** missing libc/math symbols, `bh_platform.h` assumptions, stack size, soft-float.
### M3.3 Execute Wasm
- Embedded `add.wasm` (built from `.wat`/C by wasm-ld/clang `--target=wasm32`), call `add(2,3)` via `wasm_runtime_call_wasm`. **Tests [Q]:** result 5; trap on `unreachable`; invalid module (bad magic, truncated) rejected without kernel crash; infinite recursion → stack overflow trap, not kernel fault.
### M3.4 Boundary validation
- **Tests [Q]:** OOB load/store trap; `memory.grow` limits; host function with OOB offset returns error; two instances cannot see each other’s data; WAMR pool exhaustion handled. Document findings on isolation (what is and is not enforced).
### M3.5 Sv39 spike (time-boxed, 1–2 weeks; go/no-go)
- Drop to S-mode via `mret`, build page tables, run a Wasm instance with page-aligned linear memory, remap a page range between two instances’ IPC windows. **Done:** documented result either way in DD-007.

## Phase 4 — Capabilities and IPC

### M4.1 Buffer table and capability table [H]+[Q]
- `kernel/core/{buf.c,cap.c}`; page-frame free-list (DD-004 resolved). Tests: alloc/free, slot exhaustion, generation wrap policy, rights attenuation.
### M4.2 Copy IPC baseline
- `ipc.c` copy path, host functions registered in WAMR. Tests: integrity (pattern/CRC over sizes 0..64 KiB), oversize, bad pointers.
### M4.3 Zero-copy IPC (design A)
- Move semantics, revoke-before-grant. Tests: ownership transfer, receiver reads data, sender access fails afterwards.
### M4.4 Negative security suite
- forged slot, stale slot after revoke, wrong owner, missing SEND, rights amplification, off+len overflow, double transfer, send to dead/unknown module, full queue. **Done:** every case returns the specified error code, kernel survives, and a mutation check (temporarily removing each check makes the corresponding test fail) is recorded.
### M4.5 Page-remap zero-copy (design B) — only if M3.5 succeeded.

## Phase 5 — Multiple applications and scheduling
- **M5.1** two instances, separate memories, IPC producer→consumer run sequentially. **Tests:** cross-module isolation, message integrity.
- **M5.2** cooperative round-robin with per-module native stacks (`swtch.S`), `sys_yield`, blocking `recv`, wake on send. **Tests:** deterministic interleaving log; blocked-receiver wakeup; no lost messages. **Risk:** interpreter reentrancy and stack switching; fallback DD-012.

## Phase 6 — Benchmarking
- `benchmarks/`: Wasm ping-pong apps (copy / zero-copy), sizes 16 B…1 MiB (powers of 4), N iterations × ≥10 trials, `mtime` timing printed as CSV; `linux/` baseline (pipe, Unix socket, shared memory + eventfd/semaphore) with same sizes; `analyze.py` (pandas/matplotlib): mean, median, P95, P99, throughput, confidence intervals.
- **Done:** committed raw CSVs + generated plots + methodology and caveats (QEMU not cycle-accurate; different environments). No numbers in docs that are not in a committed CSV.

## Phase 7 — Finalization
README (all required sections), CI-style `make test` running [H] and [Q], reproducible build doc, final report `docs/REPORT.md`, status table of implemented/partial/future features.

---
## Top risks

| ID | Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|---|
| R1 | WAMR won’t link freestanding (libc/math/threads) | Med | High | M3.1–3.2 before anything else; own shim; pin version |
| R2 | True zero-copy impossible without MMU | High | High (core claim) | DD-007 staged A→B, spike M3.5, honest claim |
| R3 | Isolation depends on WAMR correctness | Cert. | Med | Document in threat model; host fuzz loader |
| R4 | clang lacks libgcc builtins/soft-float | Med | Med | enable F/D or compiler-rt |
| R5 | QEMU timing not representative | High | Med | `-icount`, ratios, caveats |
| R6 | Cooperative stack switching in interpreter | Med | Med | DD-012 fallback |
| R7 | Scope creep | High | High | Phases 1–4 complete before 5; benchmark before AOT |
