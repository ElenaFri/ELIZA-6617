/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_faults.c — fault injection for the out-of-memory recovery paths.
 *
 * Every allocation in the engine funnels through the seam in src/core/alloc.h.
 * This suite arms individual allocations to fail and asserts the engine always
 * fails cleanly: it returns an error status, never a half-built object, and
 * (under ASan/Valgrind in CI) leaks nothing. Exercising these defensive
 * branches is also what lifts the OOM paths into the coverage report; see
 * docs/05-testing.md §8.
 *
 * Built by a dedicated Makefile rule that compiles the core sources directly
 * with -DELZ_ENABLE_ALLOC_HOOK, so the seam is live only here. */
#include "harness.h"

#include "core/alloc.h"
#include "core/arena.h"
#include "core/embedded.h"
#include "eliza/eliza.h"

#include <stddef.h>

/* Parse the built-in DOCTOR script, reporting status and the out pointer. */
static elz_status parse_doctor(elz_script **out)
{
    size_t len = 0;
    const char *text = elz_core_builtin_doctor_text(&len);
    *out = NULL;
    return elz_script_parse(text, len, out, NULL, 0);
}

int main(void)
{
    /* --- arena: the allocator's own failure branches --------------------- */

    /* arena struct allocation fails */
    elz_test_malloc_fail_at(0);
    CHECK(elz_arena_create(64) == NULL);

    /* arena struct succeeds, first block allocation fails */
    elz_test_malloc_fail_at(1);
    CHECK(elz_arena_create(64) == NULL);

    /* block growth inside elz_arena_alloc fails */
    elz_test_fault_reset();
    elz_arena *a = elz_arena_create(64);
    CHECK(a != NULL);
    elz_test_malloc_fail_at(0); /* next malloc (a fresh block) fails */
    CHECK(elz_arena_alloc(a, 8192) == NULL);
    /* the arena is still usable for requests that fit the current block */
    elz_test_fault_reset();
    CHECK(elz_arena_alloc(a, 8) != NULL);
    elz_arena_destroy(a);

    /* the arena-level failpoint (used by the sweeps below) */
    elz_test_fault_reset();
    a = elz_arena_create(64);
    CHECK(a != NULL);
    elz_test_arena_fail_at(0);
    CHECK(elz_arena_alloc(a, 8) == NULL);
    elz_test_fault_reset();
    elz_arena_destroy(a);

    /* --- engine: session allocation failure ------------------------------ */

    elz_test_fault_reset();
    elz_script *script = NULL;
    CHECK(parse_doctor(&script) == ELZ_OK);
    CHECK(script != NULL);

    elz_test_malloc_fail_at(0);
    elz_session *se = NULL;
    CHECK(elz_session_create(script, &se) == ELZ_ERR_NOMEM);
    CHECK(se == NULL);

    /* a session still builds normally once allocations succeed again */
    elz_test_fault_reset();
    CHECK(elz_session_create(script, &se) == ELZ_OK);
    CHECK(se != NULL);
    CHECK(elz_session_greeting(se) != NULL);
    elz_session_destroy(se);
    elz_script_free(script);

    /* Context-enabled scripts allocate a separate bounded buffer. Exercise both
     * session-allocation failure points and ensure the out pointer stays NULL. */
    const char context_text[] =
        "(HI)(WHY ((0) (YOU SAID LAST)) ((0) (GENERIC)))"
        "(NONE ((0) (FALLBACK)))()";
    elz_script *context_script = NULL;
    CHECK(elz_script_parse(context_text, sizeof(context_text) - 1, &context_script,
                           NULL, 0) == ELZ_OK);
    CHECK(context_script != NULL);
    for (long fail_at = 0; fail_at < 2; ++fail_at) {
        elz_test_malloc_fail_at(fail_at);
        se = NULL;
        CHECK(elz_session_create(context_script, &se) == ELZ_ERR_NOMEM);
        CHECK(se == NULL);
    }
    elz_test_fault_reset();
    CHECK(elz_session_create(context_script, &se) == ELZ_OK);
    CHECK(se != NULL);
    elz_session_destroy(se);
    elz_script_free(context_script);

    /* --- parser/sexpr: sweep every arena allocation during a full parse --- */

    /* One clean parse to learn how many allocations a full parse makes. */
    elz_test_fault_reset();
    CHECK(parse_doctor(&script) == ELZ_OK);
    CHECK(script != NULL);
    long arena_allocs = elz_test_arena_calls();
    long mallocs = elz_test_malloc_calls();
    elz_script_free(script);
    CHECK(arena_allocs > 0);
    CHECK(mallocs > 0);

    /* Fail each arena allocation in turn: the parse must fail without leaking
     * or returning a partial script. This reaches every "out of memory" guard
     * in the parser and the S-expression reader. */
    int ok_count = 0;
    for (long i = 0; i < arena_allocs; ++i) {
        elz_test_arena_fail_at(i);
        elz_script *s = NULL;
        elz_status st = parse_doctor(&s);
        if (st == ELZ_OK) {
            ok_count++;
            elz_script_free(s);
        } else {
            CHECK(s == NULL);
        }
    }
    /* Every in-range injection should have forced a failure. */
    CHECK_EQ_INT(ok_count, 0);

    /* Fail each raw malloc in turn (arena/block creation inside the parse). */
    for (long i = 0; i < mallocs; ++i) {
        elz_test_malloc_fail_at(i);
        elz_script *s = NULL;
        elz_status st = parse_doctor(&s);
        CHECK(st != ELZ_OK);
        CHECK(s == NULL);
    }

    /* An injection point just past the end must let the parse succeed. */
    elz_test_arena_fail_at(arena_allocs);
    script = NULL;
    CHECK(parse_doctor(&script) == ELZ_OK);
    CHECK(script != NULL);
    elz_script_free(script);

    elz_test_fault_reset();

    /* --- NULL-safety on the teardown paths ------------------------------- */
    elz_script_free(NULL);
    elz_session_destroy(NULL);

    TEST_REPORT("faults");
    return TEST_RESULT();
}
