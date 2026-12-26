#ifndef TEST_H
#define TEST_H
/* Tiny test harness shared by host builds and the kernel self-test.
 * The environment provides test_report_fail(); counters live in the runner. */
extern int test_checks, test_failures;
void test_report_fail(const char *file, int line, const char *expr);
#define CHECK(cond) do { test_checks++; \
    if (!(cond)) { test_failures++; test_report_fail(__FILE__, __LINE__, #cond); } } while (0)
#endif
