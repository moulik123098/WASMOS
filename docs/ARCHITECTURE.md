# Architecture

Status legend used throughout the repo: **Planned** (this document only) → **Implemented** →
**Tested** (with where: host / QEMU). At this moment everything below is **Planned**.

## 1. Overview

```mermaid
flowchart TB
  subgraph Wasm["Wasm applications (untrusted)"]
    A["Module A<br/>linear memory A"]
    B["Module B<br/>linear memory B"]
  end
  subgraph Kernel["Kernel (M-mode, one native address space)"]
    WAMR["WAMR interpreter<br/>(runtime, in TCB)"]
    HOST["Host-call layer<br/>sys_ipc_send / sys_ipc_recv / sys_yield / sys_log"]
    CAP["Capability tables<br/>(per module)"]
    BUF["Buffer objects<br/>(owner, rights, generation, state)"]
    IPC["IPC engine<br/>copy path | zero-copy path"]
    SCHED["Scheduler (later)"]
    PMM["Physical allocator<br/>(bump -> free-list)"]
    TRAP["Trap/timer"]
    UART["UART / panic / log"]
  end
  HW["QEMU virt: RV64, DRAM 0x80000000, UART 0x10000000, CLINT 0x02000000"]
  A --> WAMR
  B --> WAMR
  WAMR --> HOST
  HOST --> CAP --> BUF
  HOST --> IPC --> BUF
  IPC --> PMM
  WAMR --> PMM
  SCHED --> WAMR
  TRAP --> SCHED
  UART --> HW
  PMM --> HW
  TRAP --> HW
```

## 2. Trust and isolation boundaries

```mermaid
flowchart LR
  subgraph Untrusted
    W1["Wasm bytecode A"]
    W2["Wasm bytecode B"]
  end
  subgraph TCB["Trusted computing base"]
    L["WAMR loader/verifier"]
    I["WAMR interpreter (bounds checks)"]
    H["Host functions (WE write these)"]
    K["Kernel core"]
  end
  W1 -- "bytecode" --> L
  W2 -- "bytecode" --> L
  L --> I
  I -- "validated offsets only" --> H --> K
```

Isolation is **software fault isolation only**: nothing in hardware separates Wasm instances
from each other or from the kernel (all run in M-mode in one address space). The TCB therefore
includes the WAMR loader and interpreter. Phase-3.5 explores hardware-backed windows (Sv39).
See `RESEARCH.md` §4 and the threat model in §7 below.

## 3. Boot layer (`kernel/arch/riscv/`)

`entry.S` (`_start`): `csrr a0, mhartid`; non-zero harts `wfi`-park; `la sp, __stack_top`;
zero `[__bss_start, __bss_end)`; `call kmain`. `kernel.ld` places `.text.entry` first at
`0x80000000`, defines `__text_*`, `__rodata_*`, `__data_*`, `__bss_*`, `__stack_*`,
`__kernel_end`, `__heap_start`. `uart.c`: ns16550 polled TX. `panic.c`: print file:line + message,
dump `mepc/mcause/mtval`, halt via `wfi` loop (and QEMU exit through sifive_test device at
`0x100000` for automated tests **[VERIFY]**).

## 4. Memory

```
0x8000_0000  .text.entry, .text, .rodata, .data, .bss   (kernel image)
             boot stack (16 KiB, guard canary)
__kernel_end ┐
             │ managed RAM (page frames), `-m 128M`
             │  ├ WAMR pool (fixed, e.g. 8 MiB)
             │  ├ per-instance linear memories
             │  └ IPC buffer arena
0x8800_0000  end of RAM
```

* `pmm` (phase 2): bump allocator `pmm_alloc(size, align)` with checked arithmetic
  (`__builtin_add_overflow`), power-of-two alignment assertion, bounds against `[heap, end)`,
  stats (`allocs`, `bytes`, `high_water`, `failures`). Region table (`struct mem_region`:
  base, size, owner, tag) for debugging. Free-list later if buffers must be released (they
  must, for IPC buffers → likely a page-frame bitmap/free-list, decided in DD-004).
* WAMR gets one **fixed pool**; WAMR never calls into `pmm` after init. This bounds its usage
  and makes leaks visible.

## 5. Wasm runtime layer

`runtime/platform/wasmos/` implements WAMR’s platform API on our kernel: `os_malloc`→ pool
allocator, `os_printf`→UART, `os_time_get_boot_us`→`mtime`, thread/mutex/cond→ trivial
single-thread stubs (`WASM_ENABLE_THREAD_MGR=0`, so never called concurrently), `os_mmap`→
fail (AOT off). Config: interpreter only, no WASI, no libc-builtin printf, no AOT, no JIT, no
threads, no shared memory (initially), `WASM_DISABLE_HW_BOUND_CHECK=1`. `runtime/libc/` has a
minimal freestanding `string.h`/`snprintf`. Exposed to Wasm through
`wasm_runtime_register_natives("env", …)`: only the syscalls in §6.

## 6. Capabilities and IPC

```mermaid
classDiagram
  class Module { id; cap_table[N]; linear_memory }
  class CapSlot { slot_index; buf_id; rights; generation; valid }
  class Buffer { id; base_pa; len; owner_id; state; generation; refcount }
  Module "1" --> "*" CapSlot
  CapSlot "*" --> "1" Buffer
```

Buffer states: `FREE → OWNED(owner) → IN_FLIGHT(dst) → OWNED(dst)` (move) / `SHARED_RO`.

Host ABI (all arguments are `i32`; no native pointers ever cross):

| Call | Meaning |
|---|---|
| `i32 cap_t buf_alloc(len)` | allocate kernel buffer, return slot with `R|W|SEND` |
| `i32 buf_write(cap, off, wasm_ptr, n)` / `buf_read(...)` | bounded access (design A) |
| `i32 sys_ipc_send(dst_module, cap, off, len, flags)` | transfer (`flags`: COPY, MOVE, SHARE_RO) |
| `i32 sys_ipc_recv(out_msg_ptr, flags)` | receive `{cap_slot, len, sender}` struct into receiver’s linear memory (validated) |
| `i32 sys_yield()` | later |

Return values are negative `errno`-style codes; no panics on bad input.

**Send algorithm (move):** validate `cap` slot index < N → slot valid → generation matches
buffer → buffer owner == caller → rights include `SEND` → `[off,off+len)` within buffer
(overflow-safe) → dst exists and has queue space → **atomically** (single-threaded, no
preemption in kernel) revoke sender slot, bump `generation`, install new slot for dst with
attenuated rights, mark state. A replay of the old slot fails the generation check
(double-transfer prevention).

**Baseline copy IPC:** `sys_ipc_send(..., COPY)` copies `len` bytes from the sender’s linear
memory into a kernel message slot then into the receiver’s linear memory on `recv` (two
copies, as in classic microkernels) — the control for benchmarks.

**Zero-copy realization:** design A (buffer objects) then spike B (Sv39 window) — see
`RESEARCH.md` §5 and DD-007.

## 7. Threat model

**Attacker:** a malicious or buggy Wasm module (arbitrary *valid* bytecode, and also malformed
bytecode) trying to (1) read/write another module’s or the kernel’s memory, (2) forge or reuse
capabilities, (3) use a buffer after transferring it, (4) exhaust kernel resources, (5) crash
the kernel.

**In scope:** forged/out-of-range slots, stale slots, wrong-owner send, rights escalation,
offset/length overflow, double transfer, send to non-existent module, queue exhaustion,
malformed modules.

**Out of scope / assumed:** bugs in WAMR itself (documented residual risk; mitigations: pinned
version, loader fuzzing on host), physical attacks, side channels (cache/timing), DoS by CPU
spinning (cooperative scheduler cannot preempt without instruction metering — WAMR has an
`exec_env` instruction-count option [VERIFY]), trusted-boot of the module set (modules are
embedded at build time).

**Security assumption stated plainly:** with no MMU enforcement for the base design, a single
WAMR memory-safety bug compromises everything.

## 8. Scheduling (later)

Each module = one WAMR `exec_env` with its own native stack. Cooperative switching of
native stacks inside the interpreter is non-trivial: `sys_yield` is a host call *within* an
interpreter frame, so switching requires either separate native stacks per module with a
context-switch routine (`swtch.S`, save `ra/sp/s0-s11`) — chosen — or running modules to
completion and re-entering them. Round-robin queue; blocked-on-recv state; wake on send.

## 9. Directory structure

```
kernel/
  arch/riscv/   entry.S  trap.S  kernel.ld  uart.c  csr.h  timer.c
  core/         main.c  panic.c  log.c  pmm.c  cap.c  buf.c  ipc.c  sched.c
  include/      kernel/*.h
runtime/
  platform/wasmos/   (WAMR porting layer)
  libc/              string.c  snprintf.c
  wamr/              (pinned submodule or vendored subset)
apps/               *.wat / *.c sources for test Wasm modules  + built .wasm
tests/
  host/             unit tests for pure logic (pmm, cap, buf) built with host cc + ASan/UBSan
  qemu/             integration tests: run kernel, match UART output, check exit code
benchmarks/         wasm benchmark apps, linux baseline (C), analysis scripts, results/*.csv
scripts/            run-qemu.sh  test.sh  bench.sh  setup-macos.sh
docs/
Makefile  README.md  .gitignore
```

**Testability rule:** `pmm`, `cap`, `buf`, `ipc` logic is written as hardware-independent C
so it is unit-tested on the host (ASan/UBSan) **and** re-run inside QEMU as a kernel self-test.
Host results are labeled *logic tests only*.
