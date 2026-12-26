#include <kernel/pmm.h>

static int is_pow2(size_t x) { return x != 0 && (x & (x - 1)) == 0; }

int pmm_init(struct pmm *p, uintptr_t base, size_t size)
{
    uintptr_t end;
    if (size == 0 || __builtin_add_overflow(base, size, &end))
        return -1;
    p->base = p->cur = base;
    p->end = end;
    p->stats = (struct pmm_stats){0, 0, 0, 0};
    p->nregions = 0;
    return 0;
}

void *pmm_alloc(struct pmm *p, size_t size, size_t align, const char *tag, int owner)
{
    uintptr_t aligned, new_cur;

    if (size == 0 || !is_pow2(align) || p->nregions >= PMM_MAX_REGIONS)
        goto fail;
    /* Round cur up to `align`. The addition itself can overflow near the top
     * of the address space, so use the checked builtin. */
    if (__builtin_add_overflow(p->cur, align - 1, &aligned))
        goto fail;
    aligned &= ~(uintptr_t)(align - 1);
    if (__builtin_add_overflow(aligned, size, &new_cur) || new_cur > p->end)
        goto fail;

    p->stats.bytes_padding += aligned - p->cur;
    p->cur = new_cur;
    p->stats.bytes_used = p->cur - p->base;
    p->stats.allocs++;
    p->regions[p->nregions++] = (struct pmm_region){aligned, size, tag, owner};
    return (void *)aligned;
fail:
    p->stats.failures++;
    return NULL;
}

size_t pmm_bytes_free(const struct pmm *p) { return p->end - p->cur; }

int pmm_check(const struct pmm *p)
{
    uintptr_t prev_end = p->base;
    size_t payload = 0;
    if (p->base > p->cur || p->cur > p->end)
        return -1;
    for (size_t i = 0; i < p->nregions; i++) {
        const struct pmm_region *r = &p->regions[i];
        if (r->base < prev_end || r->base + r->size > p->cur)
            return -1;                 /* overlap, disorder, or out of bounds */
        prev_end = r->base + r->size;
        payload += r->size;
    }
    if (p->stats.bytes_used != p->cur - p->base ||
        p->stats.bytes_used != payload + p->stats.bytes_padding)
        return -1;
    return 0;
}
