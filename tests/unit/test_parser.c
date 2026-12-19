/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_parser.c — script parser unit tests on small purpose-built scripts. */
#include "harness.h"

#include "eliza/eliza.h"

#include <string.h>

static const char *reply_to(const char *script_text, const char *input)
{
    static char saved[512];
    elz_script *s = NULL;
    if (elz_script_parse(script_text, strlen(script_text), s ? NULL : &s, NULL, 0) != ELZ_OK) {
        return "";
    }
    elz_session *se = NULL;
    elz_session_create(s, &se);
    const char *reply = NULL;
    elz_session_respond(se, input, &reply);
    strncpy(saved, reply ? reply : "", sizeof(saved) - 1);
    saved[sizeof(saved) - 1] = '\0';
    elz_session_destroy(se);
    elz_script_free(s);
    return saved;
}

int main(void)
{
    /* rank ordering + decomposition + reassembly */
    const char *s1 = "(HI)"
                     "(ALPHA 5 ((0) (A)))"
                     "(GAMMA 9 ((0) (G)))"
                     "(NONE ((0) (FALLBACK)))"
                     "()";
    CHECK_EQ_STR(reply_to(s1, "alpha gamma"), "G"); /* GAMMA rank 9 wins */
    CHECK_EQ_STR(reply_to(s1, "nothing here"), "FALLBACK");

    /* substitution preserves keyword identity; component capture */
    const char *s2 = "(HI)"
                     "(I = YOU ((0 YOU ARE 0) (WHY ARE YOU 4)))"
                     "(ARE)"
                     "(NONE ((0) (X)))"
                     "()";
    /* "i am" -> I keyword, subst YOU; but no ARE... use "i are happy" style */
    CHECK_EQ_STR(reply_to(s2, "i are happy"), "WHY ARE YOU HAPPY");

    /* round-robin cycles through reassemblies */
    const char *s3 = "(HI)"
                     "(K 1 ((0) (ONE) (TWO)))"
                     "(NONE ((0) (X)))"
                     "()";
    elz_script *sc = NULL;
    CHECK(elz_script_parse(s3, strlen(s3), &sc, NULL, 0) == ELZ_OK);
    elz_session *se = NULL;
    elz_session_create(sc, &se);
    const char *r = NULL;
    elz_session_respond(se, "k", &r);
    CHECK_EQ_STR(r, "ONE");
    elz_session_respond(se, "k", &r);
    CHECK_EQ_STR(r, "TWO");
    elz_session_respond(se, "k", &r);
    CHECK_EQ_STR(r, "ONE");
    elz_session_destroy(se);
    elz_script_free(sc);

    /* DLIST tag membership + tag decomposition; a nested list inside the tag
     * list (and inside a set) is ignored, not mistaken for a member */
    CHECK_EQ_STR(reply_to("(HI)(MOTHER DLIST (/FAMILY (NESTED)))"
                          "(WHO ((0 (/FAMILY)) (ASKING ABOUT 2)))(NONE ((0) (X)))()",
                          "who mother"),
                 "ASKING ABOUT MOTHER");

    /* a set decomposition with a nested (ignored) list still matches members */
    CHECK_EQ_STR(reply_to("(HI)(SAY ((0 (* NOW (SKIP) THEN)) (GOT)))(NONE ((0) (X)))()",
                          "say then"),
                 "GOT");

    /* a MEMORY block with more than one transform exercises the second slot */
    CHECK_EQ_STR(reply_to("(HI)(MEMORY MM (0 MM 0 = FIRST 2) (0 MM 0 = SECOND 2))"
                          "(MM 1 ((0) (OK)))(NONE ((0) (X)))()",
                          "mm now"),
                 "OK");

    /* a bare redirect rule (=KEYWORD) captures the whole phrase, then redirects */
    CHECK_EQ_STR(reply_to("(HI)(AA (=BB))(BB ((0) (GOT 1)))(NONE ((0) (X)))()",
                          "aa now"),
                 "GOT AA NOW");

    /* a redirect written as '= KEYWORD' (spaced) resolves the same way */
    CHECK_EQ_STR(reply_to("(HI)(AA ((0) (= BB)))(BB ((0) (GOT)))(NONE ((0) (X)))()",
                          "aa"),
                 "GOT");

    /* The Russian farewell metadata alias is parsed like historical GOODBYE. */
    const char *s4 = "(ПРИВЕТ)(ПРОЩАНИЕ ДО СВИДАНИЯ)(LANG RU)"
                     "(NONE ((0) (Х)))()";
    elz_script *ru = NULL;
    CHECK(elz_script_parse(s4, strlen(s4), &ru, NULL, 0) == ELZ_OK);
    elz_session *ru_session = NULL;
    CHECK(elz_session_create(ru, &ru_session) == ELZ_OK);
    CHECK_EQ_STR(elz_session_farewell(ru_session), "ДО СВИДАНИЯ");
    CHECK_EQ_STR(elz_session_lang(ru_session), "RU");
    elz_session_destroy(ru_session);
    elz_script_free(ru);

    /* LAST is limited to normal response templates, not PRE or MEMORY. */
    const char *bad_last_pre =
        "(HI)(K ((0) (PRE (LAST) (=K))))(NONE ((0) (X)))()";
    const char *bad_last_memory =
        "(HI)(MEMORY MY (0 MY 0 = LAST))(NONE ((0) (X)))()";
    elz_script *bad = NULL;
    CHECK(elz_script_parse(bad_last_pre, strlen(bad_last_pre), &bad, NULL, 0) ==
          ELZ_ERR_PARSE);
    CHECK(bad == NULL);
    CHECK(elz_script_parse(bad_last_memory, strlen(bad_last_memory), &bad, NULL, 0) ==
          ELZ_ERR_PARSE);
    CHECK(bad == NULL);

    /* malformed script fails cleanly without crashing */
    bad = NULL;
    char err[64] = {0};
    CHECK(elz_script_parse("(HI) (OPEN ((0) (X))", 20, &bad, err, sizeof(err)) ==
          ELZ_ERR_PARSE);
    CHECK(bad == NULL);

    TEST_REPORT("parser");
    return TEST_RESULT();
}
