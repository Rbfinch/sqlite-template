/*
 * test.h - a tiny test harness: no framework, no registration, no allocation.
 *
 *     static void test_something(void) { CHECK(1 + 1 == 2); }
 *     int main(void) { RUN(test_something); return test_summary(); }
 *
 * CHECK records a failure and continues; REQUIRE also returns from the test
 * (use it when later checks would crash, e.g. on a NULL pointer).
 */
#ifndef TEST_H
#define TEST_H

#include <stdio.h>
#include <stdlib.h>

static int test_failures; /* failed checks in this test executable */
static int test_count;    /* tests run */

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            (void)fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);         \
            test_failures++;                                                                       \
        }                                                                                          \
    } while (0)

#define REQUIRE(cond)                                                                              \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            (void)fprintf(stderr, "%s:%d: REQUIRE failed: %s\n", __FILE__, __LINE__, #cond);       \
            test_failures++;                                                                       \
            return;                                                                                \
        }                                                                                          \
    } while (0)

#define RUN(test_function)                                                                         \
    do {                                                                                           \
        int failures_before = test_failures;                                                       \
        test_function();                                                                           \
        test_count++;                                                                              \
        (void)printf("%s %s\n", test_failures == failures_before ? "ok  " : "FAIL",                \
                     #test_function);                                                              \
    } while (0)

/* Print a summary; returns the process exit status for main(). */
static int test_summary(void)
{
    (void)printf("%d tests, %d failed checks\n", test_count, test_failures);
    return test_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

#endif /* TEST_H */
