/* Kernel self-test runner: executes the shared test cases on bare metal. */
#include <kernel/log.h>
#include <kernel/shutdown.h>
#include "../../tests/common/test.h"

int test_checks, test_failures;
void SELFTEST_FN(void);

void test_report_fail(const char *file, int line, const char *expr)
{
    kprintf("FAIL %s:%d: %s\n", file, line, expr);
}

void selftest_run(void)
{
    SELFTEST_FN();
    kprintf("selftest " SELFTEST_NAME ": %d checks, %d failures\n", test_checks, test_failures);
    kernel_exit(test_failures != 0);
}
