/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_errors.c — malformed scripts and invalid arguments must fail cleanly
 * (ELZ_ERR_PARSE / ELZ_ERR_INVALID), never crash, and report a message. */
#include "harness.h"

#include "eliza/eliza.h"

#include <stdio.h>
#include <string.h>

static int parse_fails(const char *text)
{
    elz_script *s = NULL;
    char err[128] = {0};
    elz_status st = elz_script_parse(text, strlen(text), &s, err, sizeof(err));
    if (s != NULL) {
        elz_script_free(s);
    }
    return st == ELZ_ERR_PARSE && err[0] != '\0';
}

int main(void)
{
    /* invalid arguments */
    elz_script *s = NULL;
    CHECK(elz_script_parse(NULL, 0, &s, NULL, 0) == ELZ_ERR_INVALID);
    CHECK(elz_script_parse("(HI)()", 6, NULL, NULL, 0) == ELZ_ERR_INVALID);

    /* each malformed script exercises a distinct diagnostic path */
    static const char *bad[] = {
        ")",                            /* sexpr: unexpected ')'                 */
        "(0",                           /* sexpr: unterminated list              */
        "(HI)(K (HELLO))()",            /* rule must start with a decomposition  */
        "(HI)(K ((0) HELLO))()",        /* reassembly must be a list             */
        "(HI)((X) ((0)(Y)))()",         /* keyword must start with a word        */
        "(HI)(K = )()",                 /* substitution missing word             */
        "(HI)(K DLIST)()",              /* DLIST must be followed by a tag list   */
        "(HI)(K 5 HELLO)()",            /* rule must be a list                   */
        "(HI)(MEMORY)()",               /* MEMORY must name a keyword             */
        "(HI)(MEMORY MY HELLO)()",      /* memory transform must be a list        */
        "(HI)(MEMORY MY (0 YOUR 0))()", /* memory transform missing '='          */
        "(HI)(MEMORY MY ((X) = Y))()",  /* list in a memory decomposition (fuzz)  */
        "(HI)(K ((0 (A B)) (Y)))()",    /* unexpected list in decomposition       */
        "(HI)(K ((0) (=)))()",          /* redirect missing keyword              */
        "(HI)(K ((0) (PRE)))()",        /* malformed PRE                         */
        "(HI)(K (= ))()",               /* bare redirect missing keyword         */
    };

    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        if (!parse_fails(bad[i])) {
            fprintf(stderr, "  did not fail cleanly: %s\n", bad[i]);
        }
        CHECK(parse_fails(bad[i]));
    }

    /* a number too large for int saturates instead of overflowing (UB) — found
     * by the parser fuzzer; must parse cleanly and answer without crashing */
    {
        elz_script *s3 = NULL;
        const char *t = "(HI)(K 999999999999999999999 ((0) (OK)))(NONE ((0) (N)))()";
        CHECK(elz_script_parse(t, strlen(t), &s3, NULL, 0) == ELZ_OK);
        if (s3 != NULL) {
            elz_session *se3 = NULL;
            CHECK(elz_session_create(s3, &se3) == ELZ_OK);
            const char *r = NULL;
            CHECK(elz_session_respond(se3, "k", &r) == ELZ_OK);
            elz_session_destroy(se3);
            elz_script_free(s3);
        }
    }

    /* a diagnostic longer than the caller's buffer is truncated, not overflowed */
    {
        elz_script *s2 = NULL;
        char tiny[3] = {'x', 'x', 'x'};
        CHECK(elz_script_parse(")", 1, &s2, tiny, sizeof(tiny)) == ELZ_ERR_PARSE);
        CHECK(tiny[sizeof(tiny) - 1] == '\0'); /* always NUL-terminated */
        CHECK(s2 == NULL);
    }

    TEST_REPORT("errors");
    return TEST_RESULT();
}
