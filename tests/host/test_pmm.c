/* HOST logic test of the allocator (not bare-metal evidence). */
#include <stdio.h>
#include "../common/test.h"
void pmm_run_tests(void);
int test_checks, test_failures;
void test_report_fail(const char *f, int l, const char *e) { printf("FAIL %s:%d: %s\n", f, l, e); }
int main(void)
{
    pmm_run_tests();
    printf("host pmm: %d checks, %d failures\n", test_checks, test_failures);
    return test_failures != 0;
}
