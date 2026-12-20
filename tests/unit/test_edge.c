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

    /* every sentence delimiter (',', '!', '?') resets an unkeyworded phrase */
    CHECK_EQ_STR(run1("(HI)(KK ((0) (OK)))(NONE ((0) (NN)))()", "zzz, yyy! www? kk"),
                 "OK");

    /* a token longer than the scan buffer is clamped, never overflowed */
    {
        static char longword[256];
        memcpy(longword, "kk ", 3);
        for (int i = 3; i < 200; ++i) {
            longword[i] = 'x';
        }
        longword[200] = '\0';
        CHECK_EQ_STR(run1("(HI)(KK ((0) (OK)))(NONE ((0) (NN)))()", longword), "OK");
    }

    /* a substitution-only word is applied but is not itself a keyword */
    CHECK_EQ_STR(run1("(HI)(DONT = DONT2)(NONE ((0) (NOKEY)))()", "dont"), "NOKEY");

    /* exact-count decomposition that cannot be satisfied falls back to NONE */
    CHECK_EQ_STR(run1("(HI)(SAY ((3) (GOT 1)))(NONE ((0) (NN)))()", "say now"), "NN");

    /* set decomposition: a matching member, then a non-matching one */
    CHECK_EQ_STR(run1("(HI)(SAY ((0 (* NOW THEN)) (GOT)))(NONE ((0) (NN)))()",
                      "say now"),
                 "GOT");
    CHECK_EQ_STR(run1("(HI)(SAY ((0 (* NOW THEN)) (GOT)))(NONE ((0) (NN)))()",
                      "say maybe"),
                 "NN");

    /* a reassembly reference past the last component is skipped */
    CHECK_EQ_STR(run1("(HI)(KK ((0) (9)))(NONE ((0) (NN)))()", "kk"), "");

    /* redirecting to an undefined keyword ends the chain; NONE then answers */
    CHECK_EQ_STR(run1("(HI)(AA ((0) (=ZZ)))(NONE ((0) (NN)))()", "aa"), "NN");

    /* a decomposition with more than ELZ_MAX_COMP elements is skipped safely */
    CHECK_EQ_STR(run1("(HI)(KK ((0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0) (X)))"
                      "(NONE ((0) (NN)))()",
                      "kk"),
                 "NN");

    /* PRE reassembly rewrites the phrase and reprocesses it through a redirect */
    CHECK_EQ_STR(run1("(HI)(KK ((0) (PRE (WAS 1) (=WHY))))"
                      "(WHY ((0) (BECAUSE 1)))(NONE ((0) (NN)))()",
                      "kk"),
                 "BECAUSE WAS KK");

    /* a NONE keyword that carries no rules yields an empty (not crashing) reply */
    CHECK_EQ_STR(run1("(HI)(KK ((SPECIFIC) (M)))(NONE)()", "kk"), "");

    /* memory round-trip: a matching MEMORY transform is stored, then replayed
     * later when the input has no keyword of its own */
    {
        const char *mscript = "(HI)(MEMORY MM (0 MM 0 = STORED 2))"
                              "(MM 1 ((0) (OK)))(NONE ((0) (NN)))()";
        elz_script *sm = NULL;
        CHECK(elz_script_parse(mscript, strlen(mscript), &sm, NULL, 0) == ELZ_OK);
        elz_session *sem = NULL;
        CHECK(elz_session_create(sm, &sem) == ELZ_OK);
        const char *mr = NULL;
        CHECK(elz_session_respond(sem, "mm here", &mr) == ELZ_OK); /* pushes memory */
        CHECK_EQ_STR(mr, "OK");
        CHECK(elz_session_respond(sem, "nothing", &mr) == ELZ_OK); /* pops memory  */
        CHECK_EQ_STR(mr, "STORED MM");
        elz_session_destroy(sem);
        elz_script_free(sm);
    }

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

    /* --- introspection API (observability; must not change behaviour) --- */

    /* a keyword rule reply records a RULE trace */
    CHECK(elz_session_respond(se, "i am sad", &r) == ELZ_OK);
    const elz_trace *t = elz_session_trace(se);
    CHECK(t != NULL);
    CHECK(t->path == ELZ_PATH_RULE);
    CHECK(t->keyword != NULL);
    CHECK(t->decomp >= 0);
    CHECK(t->reasm >= 0);
    CHECK(t->nkeys >= 1);
    CHECK(strstr(elz_session_last_tokens(se), "SAD") != NULL);
    {
        const char *w[8];
        int rk[8];
        int nk = elz_session_keystack(se, w, rk, 8);
        CHECK(nk >= 1);
        CHECK(w[0] != NULL);
        /* truncation: a max of 0 copies nothing but still reports the total */
        CHECK(elz_session_keystack(se, w, rk, 0) == nk);
    }

    /* no-keyword input with no pending memory records a NONE trace */
    elz_session_reset(se);
    CHECK(elz_session_turns(se) == 0); /* reset clears the counter */
    CHECK(elz_session_respond(se, "zxqw", &r) == ELZ_OK);
    CHECK(elz_session_trace(se)->path == ELZ_PATH_NONE);
    CHECK(elz_session_turns(se) == 1);

    /* a memory recall records a MEMORY trace */
    CHECK(elz_session_respond(se, "my problem", &r) == ELZ_OK); /* pushes a memory */
    CHECK(elz_session_memory_count(se) >= 1);
    CHECK(elz_session_respond(se, "zxqw", &r) == ELZ_OK);       /* recalls it      */
    CHECK(elz_session_trace(se)->path == ELZ_PATH_MEMORY);

    /* script keyword introspection */
    const elz_script *si = elz_session_script(se);
    CHECK(si == s);
    int kc = elz_script_keyword_count(s);
    CHECK(kc > 0);
    elz_keyword_info ki;
    CHECK(elz_script_keyword_info(s, 0, &ki) == 0);
    CHECK(ki.word != NULL);
    CHECK(elz_script_keyword_info(s, kc, &ki) == -1);   /* out of range */
    CHECK(elz_script_keyword_info(s, -1, &ki) == -1);

    /* NULL-argument guards are safe */
    elz_session *nope = NULL;
    CHECK(elz_session_create(NULL, &nope) == ELZ_ERR_INVALID);
    CHECK(elz_session_create(s, NULL) == ELZ_ERR_INVALID);
    CHECK(elz_session_respond(NULL, "x", &r) == ELZ_ERR_INVALID);
    CHECK(elz_session_respond(se, NULL, &r) == ELZ_ERR_INVALID);
    CHECK(elz_session_respond(se, "x", NULL) == ELZ_ERR_INVALID);
    elz_session_reset(NULL);
    elz_session_destroy(NULL);
    CHECK_EQ_STR(elz_session_greeting(NULL), "");
    /* introspection on NULL is safe */
    CHECK(elz_session_trace(NULL) == NULL);
    CHECK(elz_session_turns(NULL) == 0);
    CHECK(elz_session_memory_count(NULL) == 0);
    CHECK_EQ_STR(elz_session_last_tokens(NULL), "");
    CHECK(elz_session_keystack(NULL, NULL, NULL, 8) == 0);
    CHECK(elz_session_script(NULL) == NULL);
    CHECK(elz_script_keyword_count(NULL) == 0);
    CHECK(elz_script_keyword_info(NULL, 0, &ki) == -1);
    CHECK(elz_script_keyword_info(s, 0, NULL) == -1);

    /* --- long conversation: thousands of turns stay bounded (N-06) --- */
    elz_session_reset(se);
    int all_ok = 1;
    for (int i = 0; i < 5000; ++i) {
        /* cycle the memory FIFO (push), the recall path, and a keyword rule so
         * the round-robin cursors and queue wrap many times over */
        if (elz_session_respond(se, "my mother is here", &r) != ELZ_OK) all_ok = 0;
        if (elz_session_respond(se, "zxqw", &r) != ELZ_OK) all_ok = 0;
        if (elz_session_respond(se, "i am sad", &r) != ELZ_OK) all_ok = 0;
    }
    CHECK(all_ok);
    CHECK(elz_session_memory_count(se) <= 24); /* FIFO stays at its fixed cap */
    CHECK(elz_session_turns(se) == 15000);     /* every turn counted, no desync */
    CHECK(r != NULL);

    elz_session_destroy(se);
    elz_script_free(s);

    TEST_REPORT("edge");
    return TEST_RESULT();
}
