# Research Notes

> **Provenance.** Written from working knowledge of the listed projects/specs, *not* from a
> live read of each repository (the build sandbox has no network). Every claim tagged
> **[VERIFY]** must be checked against the source before it is cited in the final report.
> Nothing here is copied from the reference projects; they inform design only.

## 1. Host environment (measured, 2026-12-25)

| Item | Finding |
|---|---|
| Host | macOS, Apple Silicon (arm64) |
| Repo | `/Users/moulikbansal/Desktop/WASMOS`, empty, `git init` done, no commits |
| C compiler | Apple clang (cannot target RISC-V); Homebrew `llvm@23` **does** list `riscv32/riscv64` targets |
| Linker | Homebrew `ld.lld` present |
| RISC-V GNU gcc | **missing** |
| QEMU | **missing** (`qemu-system-riscv64` needed) |
| Other | make, cmake, gdb, wasm-ld, python3, git present; `wat2wasm` missing |

Consequence: we can cross-compile with `clang --target=riscv64-unknown-elf` + `ld.lld`; we
only need `brew install qemu` (and optionally `wabt`).

## 2. RISC-V background

**Privilege levels:** M (machine, most privileged, always present), S (supervisor, needed for
paging), U (user). QEMU `virt` with `-bios none` starts every hart in M-mode at `0x80000000`
with `a0 = hartid`, `a1 = DTB pointer`. With the default firmware OpenSBI runs in M-mode and
hands over to S-mode at `0x80200000`. The brief asks for M-mode boot, so we use `-bios none`.

**Boot sequence (M-mode):** all harts start; park harts ≠ 0 (`wfi` loop); set `sp`; zero
`.bss` (`__bss_start`..`__bss_end` linker symbols); optionally copy `.data` (not needed in
RAM-only images); set `mtvec`; call `kmain`.

**Traps:** CSRs `mtvec` (handler base/mode), `mepc` (faulting PC), `mcause` (interrupt bit +
code), `mtval` (bad address/instruction), `mstatus` (MIE, MPP, MPIE), `mie`/`mip`. A trap
entry must save all GPRs on a kernel stack (`mscratch` trick for a known stack), call C, then
`mret`. Timer interrupts: `mtimecmp` in the CLINT, `mtime` is a free-running counter.

**QEMU `virt` map (RV64) [VERIFY against `hw/riscv/virt.c`]:**

| Device | Base |
|---|---|
| CLINT (`mtime` @ +0xBFF8, `mtimecmp` @ +0x4000) | `0x0200_0000` |
| PLIC | `0x0C00_0000` |
| UART0 (ns16550a) | `0x1000_0000` |
| virtio-mmio | `0x1000_1000`… |
| DRAM | `0x8000_0000` (size from `-m`) |

UART: write bytes to THR (offset 0); poll LSR (offset 5) bit 5 (THRE) before writing. QEMU
needs no baud/divisor setup, so “UART init” is minimal. `mtime` ticks at 10 MHz on `virt`
**[VERIFY]** — this is our only on-target clock (matters for benchmarking, §7).

**ISA choice:** `rv64imac` / `lp64` ABI (no FPU initially; WAMR float ops can use soft-float
via compiler-rt/libgcc builtins — see risk R4). RV64 chosen because WAMR is far better tested
on 64-bit and Sv39 is available for the MMU option (§5).

## 3. Reference projects

**WasmOS (r1ru) [VERIFY]** — a Wasm-based OS in the style of Wasm-as-process: apps are Wasm
modules and the kernel/servers provide services through WASI-like interfaces. Takeaways:
Wasm-as-process is viable; its isolation is *software fault isolation by the runtime*, so
runtime bugs are in the TCB.

**HinaOS / microkernel-book (nuta) [VERIFY]** — educational microkernel (RISC-V, QEMU virt,
C). Takeaways: small syscall set (`ipc`, `notify`, …), message-passing with a fixed-size
inline message + page-grant for bulk data, user-space servers, a clean boot/trap structure.
We take the *shape* (small syscall surface), not code.

**WAMR** — see §4.

**RISC-V ISA manual** — Vol. II (privileged) is the authority for `mstatus`, `mtvec`, paging
(Sv39), PMP. Also relevant: **PMP** (physical memory protection) can enforce regions for
U-mode without paging, but our Wasm code runs *in the kernel's privilege level* (§5), so PMP
does not protect Wasm instances from each other.

**seL4 IPC** — endpoints are rendezvous objects; threads hold *capabilities* (CSpace slots)
with rights (R/W/Grant); messages are small (register-sized + a few message registers);
bulk data is shared via *frames mapped into both address spaces* and capabilities to
them. Capability *derivation* gives revocation (CDT). Takeaways for us: (a) capability =
(object, rights) in a per-process table indexed by small integer slot; user code never
sees object pointers; (b) bulk zero-copy in seL4 is done by *shared mappings*, not by passing
pointers; (c) Grant right controls capability transfer.

## 4. WAMR feasibility

**Architecture:** `core/iwasm/common` (runtime API, memory), `interpreter` (loader + classic
interp + fast interp), `aot` (loader for pre-compiled code), `compilation` (LLVM-based `wamrc`,
host only), `libraries` (libc-builtin, libc-wasi, thread-mgr…), `core/shared/platform/<os>`
(porting layer), `core/shared/mem-alloc` (own allocator `ems`), `core/shared/utils`.

**Porting layer:** a platform dir provides `platform_internal.h` (types, includes) and
`*_platform.c` implementing roughly: `os_malloc/os_realloc/os_free`, `os_printf/os_vprintf`,
`os_time_get_boot_us`/`os_time_thread_cputime_us`, `os_thread_*`, mutex/cond (can be stubs
if `BH_PLATFORM`-level threads disabled), `os_mmap/os_munmap/os_mprotect` (needed for AOT and
for some memory modes), `os_dcache_flush`/`os_icache_flush`. Ready-made bare-metal-ish
examples exist (`zephyr`, `freertos`, `alios`, `riot`, `nuttx`, `baremetal`-like ports
**[VERIFY the exact set]**); we write our own `platform/wasmos`.

**Interpreter vs AOT:**

| | Interpreter (classic) | Fast interp | AOT |
|---|---|---|---|
| Needs executable memory (`mmap` X) | no | no | **yes** (or XIP) |
| Needs LLVM on target | no | no | no (host `wamrc`) |
| Speed | slowest | ~2× classic, more RAM | near native |
| Porting effort | lowest | low | high (relocations, `os_mmap`, RISC-V icache) |

**Decision:** classic interpreter first. AOT is explicitly out of scope until after
benchmarks; it would also enlarge the TCB-by-loader surface. Not required for the research
claim (IPC cost, not compute speed).

**libc dependency:** WAMR expects `<string.h>`, `<stdint.h>`, `<stdarg.h>`, some of
`<math.h>` (float ops: `fabs`, `floor`, `sqrt`, `rint`…), `snprintf`. Options: (1) tiny
in-kernel libc shim (`memcpy/memset/memmove/memcmp/strlen/…` + `snprintf` subset) — chosen;
(2) picolibc/newlib — heavier dependency. Math: compiler builtins + a small set from
compiler-rt; avoidable initially by not using float opcodes in test modules (the loader still
links the code; we need the symbols to link). Soft-float 64-bit helpers come from
`compiler-rt builtins` or are avoided by `rv64imafdc` if we enable F/D (QEMU supports it —
simplest; revisit).

**Memory:** WAMR can run entirely from a user-supplied pool (`Alloc_With_Pool` in
`wasm_runtime_full_init` with `RuntimeInitArgs.mem_alloc_type`), so **no libc `malloc`
is needed** and every byte WAMR uses is inside a region *we* own and can measure. Per-instance
linear memory is allocated from that pool.

**Bounds checking:** on hosts with an MMU+signals WAMR can use guard pages (`os_mmap` +
SIGSEGV). Bare metal has none ⇒ `WASM_DISABLE_HW_BOUND_CHECK=1`; the interpreter does
explicit software bounds checks on every load/store. This is the *basis of isolation* and
also what we must trust.

**Key finding on isolation (user’s explicit concern):**
- Wasm instances in one WAMR process are isolated only by (a) the verifier/loader validating
  bytecode, and (b) per-access bounds checks against *that instance's*
  `memory_data_size`. They share one native address space with the kernel and each other.
- Therefore: a bug in WAMR, in an OS-supplied host function, or a **native pointer handed to
  Wasm** breaks isolation completely. No MMU/PMP backs it.
- Host (native) functions receive Wasm-offsets; they MUST validate with
  `wasm_runtime_validate_app_addr` / `validate_app_str_addr` and convert with
  `wasm_runtime_addr_app_to_native`. Passing raw native pointers into Wasm as `i32` is
  impossible on RV64 anyway (pointers are 64-bit) and must never be emulated by an offset
  from 0.
- Instance memory regions come from one pool: out-of-bounds at the *allocator* level
  (overflow of adjacent regions by runtime bugs) is not caught. Mitigation: guard gaps +
  canaries in debug builds, fuzzing of the loader on host.

**Biggest WAMR risks:** libc/math link surface; WAMR’s assumptions (`bh_platform.h`)
about threads/time; code size and `.data` init; stack depth of the interpreter on a small
kernel stack (give it a large dedicated stack); the `ems` allocator alignment (8/16 bytes).
Overall: **feasible**, medium effort, because the interpreter has been ported to many bare RTOSes.

## 5. Zero-copy IPC vs Wasm linear memory

**Observation.** A Wasm instance’s linear memory is one contiguous native block
`[memory_data, memory_data+size)` addressed by 32-bit offsets from 0. Wasm code can only reach
bytes inside that block. Consequences:

1. **Swapping native pointers between instances is meaningless and unsafe.** A pointer
   into A’s block is not an offset in B’s block; B cannot dereference it. If the kernel made
   B’s `memory_data` point into A’s block, B would gain access to *all* of A’s memory.
2. **A sub-range of one linear memory cannot be aliased into another** without
   hardware remapping, because B’s memory is a single contiguous native range.

**Candidate designs**

| ID | Mechanism | Zero-copy? | Isolation | Needs | Notes |
|---|---|---|---|---|---|
| A | **Kernel-owned buffer objects** in a kernel arena; modules hold *capability handles*; access only via host calls (`buf_read/write/len`) validated per access | Between modules: yes. Kernel↔Wasm access: copy per access | Strong, kernel-enforced per buffer | nothing extra | Honest but "zero-copy" only for transfer; user pays copy to *use* data |
| B | **Sv39 page remap**: each instance’s linear memory carves a page-aligned *IPC window*; transfer = map the buffer’s physical pages into receiver’s window, unmap from sender | **True zero-copy** at page granularity | Hardware-backed for the window | S-mode, paging, software bounds checks still apply; WAMR memory must be page-aligned and its `memory_data` a virtual address | Real research contribution; high effort; QEMU supports it |
| C | **Wasm multi-memory** (memory index 1 = shared arena imported by the module) | yes | **Weak**: bounds only per arena, not per buffer, so receiver can read other buffers | WAMR multi-memory support [VERIFY] | Rejected for security |
| D | Single shared linear memory for all modules | yes | none | — | Rejected |

**Plan:** implement **A** first as the *correct, testable capability/ownership core*
(buffer table, rights, transfer, revocation, double-transfer). In parallel, run a
time-boxed **spike** (Phase 3.5) for **B**. If B works, “zero-copy” = B (and A remains as the
slow-path/ablation). If B fails, we report A honestly as “copy-free transfer with
kernel-mediated access” and do **not** call it page-level zero-copy. The decision is recorded
in `DESIGN_DECISIONS.md` (DD-007) and is gated on measured evidence.

## 6. Capability security (design inputs)

- Capability = `{object_id, type, rights, generation}` stored **in kernel**; modules hold only
  a small integer slot index in a per-module table (seL4 CSpace style). Unforgeable
  because the integer is meaningless outside the owner’s table. A *generation* counter on the
  buffer object defeats use-after-revoke/ABA.
- Rights: `READ`, `WRITE`, `SEND` (may transfer), `GRANT`, `RECV`.
- Transfer semantics: **move** (sender loses cap; sender’s access is revoked before receiver’s
  appears — avoids TOCTOU) vs **share** (read-only view; both hold cap). Both modeled.
- Rights can only be *attenuated* on transfer, never amplified.

## 7. Benchmarking research

- QEMU TCG timing is **not cycle-accurate**; `mtime` counts virtual or host-derived time
  [VERIFY `-icount`]. Use `-icount shift=0` for deterministic *instruction-proportional*
  timing and report results as such. Do not compare absolute nanoseconds with Linux as if
  equivalent; Linux numbers come from the native host (pipe / Unix socket / shared-mem
  baseline). Compare *ratios and scaling with payload size* and state caveats.
- Use `rdtime`/`mtime` read on target; run N≥1000 iterations × several trials; emit CSV over
  UART; host script computes mean/median/P95/P99 and plots (matplotlib).

## 8. Open questions

1. Exact WAMR version/tag and its supported baremetal platform skeletons.
2. Whether WAMR’s memory instance can use a page-aligned, MMU-mapped base cleanly (spike).
3. Whether rv64 soft-float needs compiler-rt or enable `d`.
4. QEMU `mtime` frequency and `-icount` behavior.
