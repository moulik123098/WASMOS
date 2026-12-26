/* Allocator test cases. Compiled twice:
 *   host   -> tests/host (ASan/UBSan)  : logic test only
 *   kernel -> TEST=pmm in QEMU         : bare-metal evidence */
#include <kernel/pmm.h>
#include "test.h"

#define ARENA_ADDR 0x10000UL   /* fake addresses are fine: pmm never dereferences */

static void test_basic_and_alignment(void)
{
    struct pmm p;
    CHECK(pmm_init(&p, ARENA_ADDR + 1, 0x10000) == 0);   /* misaligned base on purpose */
    for (size_t a = 1; a <= 4096; a <<= 1) {
        uintptr_t x = (uintptr_t)pmm_alloc(&p, 3, a, "t", 1);
        CHECK(x != 0);
        CHECK(x % a == 0);
    }
    CHECK(pmm_check(&p) == 0);
    CHECK(p.stats.allocs == 13);
}

static void test_invalid_requests(void)
{
    struct pmm p;
    pmm_init(&p, ARENA_ADDR, 4096);
    CHECK(pmm_alloc(&p, 0, 8, "t", 0) == NULL);          /* zero size */
    CHECK(pmm_alloc(&p, 8, 0, "t", 0) == NULL);          /* align 0 */
    CHECK(pmm_alloc(&p, 8, 3, "t", 0) == NULL);          /* not power of two */
    CHECK(pmm_alloc(&p, 8, 24, "t", 0) == NULL);
    CHECK(p.stats.failures == 4);
    CHECK(p.stats.allocs == 0 && p.cur == p.base);       /* state untouched */
}

static void test_exhaustion_and_bounds(void)
{
    struct pmm p;
    pmm_init(&p, ARENA_ADDR, 4096);
    CHECK(pmm_alloc(&p, 4097, 1, "t", 0) == NULL);       /* one byte too big */
    CHECK(pmm_alloc(&p, 4096, 1, "t", 0) != NULL);       /* exact fit */
    CHECK(pmm_bytes_free(&p) == 0);
    CHECK(pmm_alloc(&p, 1, 1, "t", 0) == NULL);          /* now full */
    CHECK(pmm_check(&p) == 0);

    pmm_init(&p, ARENA_ADDR, 4096);
    pmm_alloc(&p, 1, 1, "t", 0);
    CHECK(pmm_alloc(&p, 4095, 4096, "t", 0) == NULL);    /* alignment padding pushes past end */
    CHECK(pmm_alloc(&p, 4095, 1, "t", 0) != NULL);
}

static void test_overflow(void)
{
    struct pmm p;
    /* Exclusive end == 2^64 is unrepresentable, so such a range is rejected. */
    CHECK(pmm_init(&p, UINTPTR_MAX - 4095, 4096) == -1);
    /* Largest representable range at the top of the address space. */
    CHECK(pmm_init(&p, UINTPTR_MAX - 4095, 4095) == 0);
    CHECK(pmm_alloc(&p, SIZE_MAX, 1, "t", 0) == NULL);           /* size overflow */
    CHECK(pmm_alloc(&p, 16, (size_t)1 << 63, "t", 0) == NULL);   /* align overflow */
    CHECK(pmm_alloc(&p, SIZE_MAX - 8, 8, "t", 0) == NULL);
    CHECK(pmm_alloc(&p, 4095, 1, "t", 0) != NULL);               /* legit: ends at UINTPTR_MAX */
    CHECK(pmm_init(&p, UINTPTR_MAX - 10, 100) == -1);            /* init range wraps */
    CHECK(pmm_init(&p, 0x1000, 0) == -1);
}

static void test_stats_and_regions(void)
{
    struct pmm p;
    pmm_init(&p, ARENA_ADDR, 0x10000);
    pmm_alloc(&p, 10, 1, "a", 1);
    pmm_alloc(&p, 10, 64, "b", 2);                       /* forces 54 bytes padding */
    CHECK(p.stats.bytes_padding == 54);
    CHECK(p.stats.bytes_used == 64 + 10);
    CHECK(p.nregions == 2);
    CHECK(p.regions[1].owner == 2 && p.regions[1].size == 10);
    CHECK(p.regions[1].base == ARENA_ADDR + 64);
    CHECK(pmm_check(&p) == 0);
    p.regions[0].size = 1000;                            /* corrupt: overlap */
    CHECK(pmm_check(&p) == -1);                          /* checker detects it */
}

static void test_region_table_full(void)
{
    struct pmm p;
    pmm_init(&p, ARENA_ADDR, 0x10000);
    for (int i = 0; i < PMM_MAX_REGIONS; i++)
        CHECK(pmm_alloc(&p, 1, 1, "t", 0) != NULL);
    CHECK(pmm_alloc(&p, 1, 1, "t", 0) == NULL);          /* metadata full => refuse */
    CHECK(pmm_check(&p) == 0);
}

void pmm_run_tests(void)
{
    test_basic_and_alignment();
    test_invalid_requests();
    test_exhaustion_and_bounds();
    test_overflow();
    test_stats_and_regions();
    test_region_table_full();
}
