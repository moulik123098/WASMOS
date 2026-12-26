#ifndef KERNEL_PMM_H
#define KERNEL_PMM_H
/* Physical memory manager: a checked bump allocator with region metadata.
 *
 * Hardware-independent on purpose (no MMIO, no linker symbols) so the same
 * code is unit-tested on the host and self-tested inside QEMU.
 * Memory is never freed individually; a free-list comes in M4.1 when IPC
 * buffers need release.
 */
#include <stddef.h>
#include <stdint.h>

#define PMM_MAX_REGIONS 64

struct pmm_region {
    uintptr_t base;
    size_t    size;
    const char *tag;     /* static string describing the purpose */
    int       owner;     /* module id, or PMM_OWNER_KERNEL */
};
#define PMM_OWNER_KERNEL (-1)

struct pmm_stats {
    size_t allocs;       /* successful allocations */
    size_t failures;     /* rejected requests (bad args or out of memory) */
    size_t bytes_used;   /* cur - base: payload + alignment padding */
    size_t bytes_padding;/* portion of bytes_used lost to alignment */
};

struct pmm {
    uintptr_t base, cur, end;
    struct pmm_stats stats;
    size_t nregions;
    struct pmm_region regions[PMM_MAX_REGIONS];
};

/* Manage [base, base+size). Returns 0 on success, -1 if the range is empty or
 * wraps around the address space. */
int pmm_init(struct pmm *p, uintptr_t base, size_t size);

/* Allocate `size` bytes aligned to `align` (power of two). Returns NULL on any
 * error: zero size, bad alignment, overflow, exhaustion, region table full.
 * Memory is NOT zeroed. */
void *pmm_alloc(struct pmm *p, size_t size, size_t align, const char *tag, int owner);

size_t pmm_bytes_free(const struct pmm *p);

/* Walks regions and checks invariants (ordered, in bounds, non-overlapping,
 * stats consistent). Returns 0 if consistent. */
int pmm_check(const struct pmm *p);

#endif
