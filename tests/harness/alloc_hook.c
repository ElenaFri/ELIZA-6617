/* SPDX-License-Identifier: GPL-3.0-or-later */
/* alloc_hook.c — test-only implementation of the core allocation seam
 * (src/core/alloc.h). Compiled, with -DELZ_ENABLE_ALLOC_HOOK, only into the
 * fault-injection test (tests/unit/test_faults.c); never into the shipped
 * libraries. It counts fallible allocations and forces a chosen one to fail so
 * the engine's out-of-memory branches can be exercised. See docs/05-testing.md.
 */
#include "core/alloc.h"

#ifdef ELZ_ENABLE_ALLOC_HOOK

#include <stdlib.h>

static long g_malloc_fail_at = -1; /* index of the malloc to fail; -1 = none    */
static long g_arena_fail_at = -1;  /* index of the arena alloc to fail; -1 = none */
static long g_malloc_seen = 0;
static long g_arena_seen = 0;

void elz_test_fault_reset(void)
{
    g_malloc_fail_at = -1;
    g_arena_fail_at = -1;
    g_malloc_seen = 0;
    g_arena_seen = 0;
}

void elz_test_malloc_fail_at(long n)
{
    g_malloc_fail_at = n;
    g_malloc_seen = 0;
}

void elz_test_arena_fail_at(long n)
{
    g_arena_fail_at = n;
    g_arena_seen = 0;
}

void *elz_test_malloc(size_t n)
{
    long i = g_malloc_seen++;
    if (g_malloc_fail_at >= 0 && i == g_malloc_fail_at) {
        return NULL;
    }
    return malloc(n);
}

int elz_test_arena_alloc_fails(void)
{
    long i = g_arena_seen++;
    return (g_arena_fail_at >= 0 && i == g_arena_fail_at) ? 1 : 0;
}

long elz_test_malloc_calls(void)
{
    return g_malloc_seen;
}

long elz_test_arena_calls(void)
{
    return g_arena_seen;
}

#endif /* ELZ_ENABLE_ALLOC_HOOK */
