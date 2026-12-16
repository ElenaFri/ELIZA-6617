/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_edge.c — engine control paths and edge cases on small purpose-built
 * scripts: NEWKEY fall-through, exact-count decomposition, no-match fallback,
 * redirect cycles, missing NONE, memory edge cases, scan edges, NULL guards. */
#include "harness.h"

#include "eliza/eliza.h"

#include "core/embedded.h"

#include <string.h>

/* Parse `script`, respond once to `input`, return the reply (static buffer). */
static const char *run1(const char *script, const char *input)
{
    static char saved[1024];
    elz_script *s = NULL;
    if (elz_script_parse(script, strlen(script), &s, NULL, 0) != ELZ_OK) {
        return "<parse-fail>";
    }
    elz_session *se = NULL;
    elz_session_create(s, &se);
    const char *r = NULL;
    elz_session_respond(se, input, &r);
    strncpy(saved, r != NULL ? r : "", sizeof(saved) - 1);
    saved[sizeof(saved) - 1] = '\0';
    elz_session_destroy(se);
    elz_script_free(s);
    return saved;
}

int main(void)
{
    /* NEWKEY: top keyword yields, next keyword answers */
    CHECK_EQ_STR(run1("(HI)(TOP 9 ((0) (NEWKEY)))(NXT 1 ((0) (FELL THROUGH)))"
                      "(NONE ((0) (N)))()",
                      "top nxt"),
                 "FELL THROUGH");

    /* exact-count decomposition element */
    CHECK_EQ_STR(run1("(HI)(SAY ((2) (GOT 1)))(NONE ((0) (N)))()", "say now"),
                 "GOT SAY NOW");

    /* keyword present but no decomposition matches -> NONE fallback */
    CHECK_EQ_STR(run1("(HI)(KK ((SPECIFICWORD) (M)))(NONE ((0) (FB)))()", "kk"), "FB");

    /* redirect cycle hits the depth limit, then falls back to NONE */
    CHECK_EQ_STR(run1("(HI)(AA ((0) (=BB)))(BB ((0) (=AA)))(NONE ((0) (N)))()", "aa"),
                 "N");

    /* no NONE keyword + no keyword in input -> empty reply (no crash) */
    CHECK_EQ_STR(run1("(HI)(KK ((SPECIFICWORD) (M)))()", "zzz"), "");

    /* memory keyword fires but its decomposition does not match -> no push */
    CHECK_EQ_STR(run1("(HI)(MEMORY MM (0 ZZZ 0 = GOT 3))(MM 1 ((0) (OK)))"
                      "(NONE ((0) (N)))()",
                      "mm"),
                 "OK");

    /* --- scan edges + memory eviction on the real DOCTOR script --- */
    size_t len = 0;
    const char *doc = elz_core_builtin_doctor_text(&len);
    elz_script *s = NULL;
    CHECK(elz_script_parse(doc, len, &s, NULL, 0) == ELZ_OK);
    elz_session *se = NULL;
    CHECK(elz_session_create(s, &se) == ELZ_OK);
    const char *r = NULL;

    /* a leading "BUT" delimiter resets the phrase */
    CHECK(elz_session_respond(se, "but i am sad", &r) == ELZ_OK);
    CHECK(strstr(r, "SAD") != NULL);

    /* non-word characters are dropped */
    CHECK(elz_session_respond(se, "i am #sad!", &r) == ELZ_OK);
    CHECK(r != NULL);

    /* a very long line exercises the scratch-space limit without crashing */
    static char big[5000];
    size_t p = 0;
    while (p < sizeof(big) - 8) {
        memcpy(big + p, "word ", 5);
        p += 5;
    }
    big[p] = '\0';
    CHECK(elz_session_respond(se, big, &r) == ELZ_OK);

    /* more than ELZ_MEM_CAP memory pushes exercises eviction of the oldest */
    for (int i = 0; i < 30; ++i) {
        CHECK(elz_session_respond(se, "my problem.", &r) == ELZ_OK);
    }

    /* NULL-argument guards are safe */
    elz_session *nope = NULL;
    CHECK(elz_session_create(NULL, &nope) == ELZ_ERR_INVALID);
    CHECK(elz_session_respond(NULL, "x", &r) == ELZ_ERR_INVALID);
    CHECK(elz_session_respond(se, NULL, &r) == ELZ_ERR_INVALID);
    elz_session_reset(NULL);
    elz_session_destroy(NULL);
    CHECK_EQ_STR(elz_session_greeting(NULL), "");

    elz_session_destroy(se);
    elz_script_free(s);

    TEST_REPORT("edge");
    return TEST_RESULT();
}
