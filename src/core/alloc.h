/* SPDX-License-Identifier: GPL-3.0-or-later */
/* alloc.h — allocation seam for the core engine.
 *
 * Production builds route straight to libc malloc with zero overhead. When
 * ELZ_ENABLE_ALLOC_HOOK is defined (test builds only), every fallible
 * allocation goes through a test hook so the fault-injection suite can force a
 * chosen allocation to fail and exercise the engine's out-of-memory recovery
 * paths. The hook is implemented in tests/harness/alloc_hook.c and is never
 * linked into the shipped libraries. See docs/05-testing.md §8.
 */
#ifndef ELZ_CORE_ALLOC_H
#define ELZ_CORE_ALLOC_H

#include <stdlib.h>

#ifdef ELZ_ENABLE_ALLOC_HOOK

/* Replacement for malloc; may return NULL on demand (test harness). */
void *elz_test_malloc(size_t n);

/* Returns non-zero when the current arena allocation must be failed. */
int elz_test_arena_alloc_fails(void);

#define ELZ_MALLOC(n) elz_test_malloc(n)

/* Placed at each arena-allocation entry point. Returns NULL from the enclosing
 * function when the harness has armed this allocation to fail. Expands to a
 * harmless no-op (so it costs nothing and perturbs no coverage) otherwise. */
#define ELZ_ARENA_FAILPOINT()                                                  \
    do {                                                                       \
        if (elz_test_arena_alloc_fails()) {                                    \
            return NULL;                                                       \
        }                                                                      \
    } while (0)

/* Harness controls (see tests/harness/alloc_hook.c). Arming an allocation to
 * fail also resets that allocator's call counter, so the index is relative to
 * the arming call. */
void elz_test_fault_reset(void);
void elz_test_malloc_fail_at(long n); /* fail the n-th malloc; -1 disables  */
void elz_test_arena_fail_at(long n);  /* fail the n-th arena alloc; -1 off  */
long elz_test_malloc_calls(void);     /* mallocs seen since last reset/arm   */
long elz_test_arena_calls(void);      /* arena allocs seen since reset/arm   */

#else /* production: no instrumentation, no cost */

#define ELZ_MALLOC(n) malloc(n)
#define ELZ_ARENA_FAILPOINT() ((void)0)

#endif /* ELZ_ENABLE_ALLOC_HOOK */

#endif /* ELZ_CORE_ALLOC_H */
