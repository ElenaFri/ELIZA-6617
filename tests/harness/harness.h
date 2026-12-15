/* SPDX-License-Identifier: GPL-3.0-or-later */
/* harness.h — minimal, dependency-free unit-test harness.
 *
 * Each test is a standalone executable: a single translation unit that includes
 * this header, runs CHECK*() assertions, then returns TEST_RESULT(). The runner
 * (the Makefile `test` target) treats a non-zero exit as failure.
 * See docs/05-testing.md §1.
 */
#ifndef ELZ_TEST_HARNESS_H
#define ELZ_TEST_HARNESS_H

#include <stdio.h>
#include <string.h>

static int elz_test_checks = 0;
static int elz_test_fails = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        elz_test_checks++;                                                     \
        if (!(cond)) {                                                         \
            elz_test_fails++;                                                  \
            fprintf(stderr, "  FAIL %s:%d: CHECK(%s)\n", __FILE__, __LINE__,   \
                    #cond);                                                    \
        }                                                                      \
    } while (0)

#define CHECK_EQ_INT(a, b)                                                     \
    do {                                                                       \
        long elz_a = (long)(a);                                               \
        long elz_b = (long)(b);                                               \
        elz_test_checks++;                                                     \
        if (elz_a != elz_b) {                                                  \
            elz_test_fails++;                                                  \
            fprintf(stderr, "  FAIL %s:%d: %s == %s (%ld != %ld)\n", __FILE__, \
                    __LINE__, #a, #b, elz_a, elz_b);                          \
        }                                                                      \
    } while (0)

#define CHECK_EQ_STR(a, b)                                                     \
    do {                                                                       \
        const char *elz_a = (a);                                              \
        const char *elz_b = (b);                                              \
        elz_test_checks++;                                                     \
        if (elz_a == NULL || elz_b == NULL || strcmp(elz_a, elz_b) != 0) {     \
            elz_test_fails++;                                                  \
            fprintf(stderr, "  FAIL %s:%d: %s == %s (\"%s\" != \"%s\")\n",     \
                    __FILE__, __LINE__, #a, #b, elz_a ? elz_a : "(null)",      \
                    elz_b ? elz_b : "(null)");                                 \
        }                                                                      \
    } while (0)

#define TEST_REPORT(name)                                                     \
    do {                                                                       \
        if (elz_test_fails == 0) {                                             \
            printf("ok   %-14s (%d checks)\n", (name), elz_test_checks);       \
        } else {                                                               \
            printf("FAIL %-14s (%d of %d checks failed)\n", (name),            \
                   elz_test_fails, elz_test_checks);                           \
        }                                                                      \
    } while (0)

#define TEST_RESULT() (elz_test_fails == 0 ? 0 : 1)

#endif /* ELZ_TEST_HARNESS_H */
