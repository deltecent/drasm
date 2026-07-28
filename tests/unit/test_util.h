/* Tiny assert-based unit-test harness (no external framework). */
#ifndef DRASM_TEST_UTIL_H
#define DRASM_TEST_UTIL_H

#include <stdio.h>

static int drasm_test_failures = 0;
static int drasm_test_checks = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        drasm_test_checks++;                                                   \
        if (!(cond)) {                                                         \
            drasm_test_failures++;                                             \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
        }                                                                      \
    } while (0)

#define CHECK_EQ_INT(got, want)                                                \
    do {                                                                       \
        drasm_test_checks++;                                                   \
        long g_ = (long)(got), w_ = (long)(want);                              \
        if (g_ != w_) {                                                        \
            drasm_test_failures++;                                             \
            fprintf(stderr, "  FAIL %s:%d: %s == %s (got %ld, want %ld)\n",    \
                    __FILE__, __LINE__, #got, #want, g_, w_);                  \
        }                                                                      \
    } while (0)

#define TEST_MAIN_RETURN()                                                     \
    do {                                                                       \
        fprintf(stderr, "%s: %d checks, %d failures\n", __FILE__,              \
                drasm_test_checks, drasm_test_failures);                       \
        return drasm_test_failures ? 1 : 0;                                    \
    } while (0)

#endif /* DRASM_TEST_UTIL_H */
