/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_arena.c — unit tests for the region allocator. */
#include "harness.h"

#include "core/arena.h"

#include <string.h>

int main(void)
{
    elz_arena *a = elz_arena_create(64);
    CHECK(a != NULL);

    /* strdup round-trips */
    char *s = elz_arena_strdup(a, "hello");
    CHECK(s != NULL);
    CHECK_EQ_STR(s, "hello");

    /* distinct allocations don't overlap */
    void *p1 = elz_arena_alloc(a, 1);
    void *p2 = elz_arena_alloc(a, 1);
    CHECK(p1 != NULL);
    CHECK(p2 != NULL);
    CHECK(p1 != p2);

    /* a request larger than the block size still succeeds (dedicated block) */
    unsigned char *big = elz_arena_alloc(a, 4096);
    CHECK(big != NULL);
    memset(big, 0xab, 4096);
    CHECK_EQ_INT(big[0], 0xab);
    CHECK_EQ_INT(big[4095], 0xab);

    /* zero-size allocation is valid and non-NULL */
    CHECK(elz_arena_alloc(a, 0) != NULL);

    CHECK(elz_arena_total_allocated(a) >= 4096);

    /* NULL-safety */
    elz_arena_destroy(NULL);
    CHECK_EQ_INT(elz_arena_total_allocated(NULL), 0);
    CHECK(elz_arena_alloc(NULL, 8) == NULL);     /* NULL arena             */
    CHECK(elz_arena_strdup(a, NULL) == NULL);    /* NULL source string     */
    CHECK(elz_arena_strdup(NULL, "x") == NULL);  /* alloc fails -> no copy  */

    elz_arena_destroy(a);

    TEST_REPORT("arena");
    return TEST_RESULT();
}
