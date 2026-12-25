# Design Decisions

Format: context → decision → alternatives → consequences. Status: *Accepted*, *Provisional*
(needs evidence), *Open*.

## DD-001 RV64 (rv64imac, lp64) on QEMU `virt` — Accepted
WAMR is best exercised on 64-bit; Sv39 available for the MMU spike. Alternative RV32 is
smaller but weaker WAMR coverage and no Sv39. Consequence: host pointers are 64-bit; Wasm
offsets are 32-bit, so there is a hard type boundary between them (good for safety).
F/D extensions: decide in Phase 3 (DD-003 footnote).

## DD-002 Toolchain: Homebrew LLVM (`clang --target=riscv64-unknown-elf` + `ld.lld`) — Accepted
Already installed; supports RISC-V; avoids a long GCC build. Alternative: `riscv-gnu-toolchain`
(`brew install`, slow). Make the compiler a variable (`CC`) so GCC also works. Risk: clang
needs `compiler-rt` builtins for soft-float/128-bit ops since there is no libgcc; fallback: enable
F/D, or hand-write needed helpers. `-ffreestanding -nostdlib -mcmodel=medany -fno-pic`.

## DD-003 Boot in M-mode with `-bios none` — Accepted
Matches the brief; no firmware dependency; we own CLINT timer and traps. Alternative:
S-mode under OpenSBI (more conventional, gives SBI timer/console). Consequence: no S-mode
paging unless we `mret` into S-mode ourselves (Phase 3.5, if the MMU spike proceeds).

## DD-004 Physical memory: bump allocator first, then page-frame free-list — Provisional
Bump is trivial and testable; WAMR gets a fixed pool so it does not need a general allocator.
IPC buffers need release, so Phase 4 introduces a page-granular free-list/bitmap. Do not build
it earlier.

## DD-005 WAMR: classic interpreter, own platform layer, pool allocator, no libc malloc — Accepted
Smallest port, no executable memory, bounded memory. AOT/fast-interp are post-benchmark
options. `WASM_DISABLE_HW_BOUND_CHECK=1`; rely on software bounds checks. Pin an exact WAMR tag.

## DD-006 Capabilities = per-module slot tables of `{buf_id, rights, generation}` — Accepted
Unforgeable by construction (indices into a kernel-held table; kernel objects never exposed),
generation counter prevents stale use, rights attenuate-only. Alternative: cryptographic
tokens (unnecessary: single trust domain kernel, no network). Alternative: global capability
IDs (guessable → need a check on holder anyway).

## DD-007 Zero-copy mechanism — **Open, gated by evidence**
Pointer swapping is rejected (see RESEARCH §5). Staged plan: **A** kernel-owned buffer
objects (always built; also security core) → **B** Sv39 page-remap window (spike in Phase 3.5).
Success criterion for B: a buffer written by A is readable by B through B’s *own linear
memory offsets* with no byte copy, and B cannot read any page A did not transfer; checked by
tests. If B fails or exceeds the time-box, the README states that zero-copy means "copy-free
transfer; access mediated by the kernel". Multi-memory arena (C) rejected: no per-buffer
isolation.

## DD-008 Copy IPC baseline — Accepted
Two-copy (sender→kernel slot→receiver) kernel IPC with identical API and identical
capability/permission checks as zero-copy, so the benchmark isolates the data-movement cost.

## DD-009 Move vs share semantics — Accepted
Default `MOVE`: sender loses access atomically (revoke-then-grant). `SHARE_RO` optional
later; writable sharing is not offered (avoids TOCTOU on message contents).

## DD-010 Testing split — Accepted
1. Host unit tests (pure logic, ASan/UBSan) — never counted as bare-metal evidence.
2. QEMU integration tests (kernel built for RISC-V, assertions over UART, exit via
   test-finisher device).
3. Bare-metal claims in README cite QEMU tests only. QEMU ≠ real hardware, stated.

## DD-011 Benchmark timing — Provisional
Read `mtime` (10 MHz → 100 ns resolution [VERIFY]) around batches of N operations, not single
ops; report per-op = batch/N. Use `-icount` for repeatability and document that results are
QEMU-relative, not wall-clock hardware figures. Linux baseline is native on the macOS/Linux host:
compare scaling shapes and ratios, and state environment differences.

## DD-012 Cooperative scheduler uses separate native stacks per module — Provisional
Needed because `yield` occurs deep inside the interpreter. Decided in Phase 5; may be
replaced by run-to-completion message-driven modules if stack switching proves fragile.
