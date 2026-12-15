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

    /* malformed script fails cleanly without crashing */
    elz_script *bad = NULL;
    char err[64] = {0};
    CHECK(elz_script_parse("(HI) (OPEN ((0) (X))", 20, &bad, err, sizeof(err)) ==
          ELZ_ERR_PARSE);
    CHECK(bad == NULL);

    TEST_REPORT("parser");
    return TEST_RESULT();
}
