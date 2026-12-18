/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_ext.c — the ext module: external script loading + the enriched script.
 * Run from the repo root (as `make test` does) so the script path resolves. */
#include "harness.h"

#include "eliza/eliza.h"
#include "eliza/ext.h"

#include <string.h>

static const char *reply(elz_session *se, const char *input)
{
    const char *r = NULL;
    elz_session_respond(se, input, &r);
    return r != NULL ? r : "";
}

int main(void)
{
    CHECK(elz_ext_build_info() != NULL);

    /* loader error handling */
    elz_script *s = NULL;
    char err[128] = {0};
    CHECK(elz_ext_load_script_file("does/not/exist.eliza", &s, err, sizeof(err)) ==
          ELZ_ERR_IO);
    CHECK(s == NULL);
    CHECK(err[0] != '\0');
    CHECK(elz_ext_load_script_file(NULL, &s, NULL, 0) == ELZ_ERR_INVALID);

    /* the shipped enriched script loads and still behaves like DOCTOR... */
    s = NULL;
    elz_status st =
        elz_ext_load_script_file("scripts/doctor-extended.eliza", &s, err, sizeof(err));
    CHECK(st == ELZ_OK);
    if (st != ELZ_OK) {
        TEST_REPORT("ext");
        return TEST_RESULT();
    }

    elz_session *se = NULL;
    CHECK(elz_session_create(s, &se) == ELZ_OK);

    /* historical behaviour preserved */
    CHECK_EQ_STR(reply(se, "Men are all alike."), "IN WHAT WAY");

    /* ...and the enriched vocabulary works */
    CHECK(strstr(reply(se, "my grandmother visits us"), "FAMILY") != NULL);
    CHECK(reply(se, "i feel lonely")[0] != '\0');
    CHECK(reply(se, "i love my dog")[0] != '\0');
    CHECK(reply(se, "work is stressful")[0] != '\0');
    /* a new emotion word is recognised by the enlarged SAD set */
    CHECK(strstr(reply(se, "i am miserable"), "MISERABLE") != NULL);

    /* The enriched YES keyword reads the *flavour* of an affirmation instead of
     * answering everything with one generic line. It reflects stated beliefs,
     * hands substantive statements to the keyword that handles them best (so
     * "yes i am sad" earns the same empathy as "i am sad"), routes hedges and
     * reasons to the PERHAPS/BECAUSE handlers, and distinguishes emphatic,
     * agreeing, reluctant and bare affirmations. */
    CHECK_EQ_STR(reply(se, "yes i think so"), "WHY DO YOU THINK THAT"); /* belief  */
    CHECK(strstr(reply(se, "yes i am sad"), "SAD") != NULL);       /* -> I keyword  */
    CHECK(strstr(reply(se, "yes you are right"), "RIGHT") != NULL); /* -> YOU keyword */
    CHECK_EQ_STR(reply(se, "yes maybe"), "YOU DON'T SEEM QUITE CERTAIN"); /* ->PERHAPS */
    CHECK_EQ_STR(reply(se, "yes absolutely"), "YOU SOUND VERY SURE OF THAT"); /* emphatic */
    CHECK_EQ_STR(reply(se, "yes of course"), "YOU TAKE THAT FOR GRANTED");
    CHECK_EQ_STR(reply(se, "yes exactly"), "I AM GLAD WE SEE IT THE SAME WAY");
    CHECK_EQ_STR(reply(se, "yes i guess"), "YOU DON'T SOUND VERY CONVINCED"); /* reluctant */
    CHECK_EQ_STR(reply(se, "yes"), "YOU SEEM QUITE POSITIVE");     /* bare: generic */

    /* NO is enriched the same way, with one crucial difference: a denied state
     * is handled in the NO rule itself. Routing "no i am not sad" to the I
     * keyword would drop the NOT and misread it as "i am sad"; here it must not. */
    CHECK_EQ_STR(reply(se, "no"), "ARE YOU SAYING 'NO' JUST TO BE NEGATIVE");
    CHECK_EQ_STR(reply(se, "no i am not sad"), "WHAT ARE YOU THEN"); /* NOT kept */
    CHECK(strstr(reply(se, "no i am not sad"), "SORRY") == NULL);    /* no false empathy */
    CHECK_EQ_STR(reply(se, "no not really"), "YOU DON'T SOUND ENTIRELY SURE");
    CHECK_EQ_STR(reply(se, "no thank you"), "THERE IS NO NEED TO BE SO POLITE");
    CHECK(strstr(reply(se, "no you are not helpful"), "NOT HELPFUL") != NULL); /* ->YOU keeps NOT */
    CHECK_EQ_STR(reply(se, "no absolutely not"), "YOU ARE VERY FIRM ABOUT THAT");

    /* social acknowledgements + the "i don't know" idiom */
    CHECK_EQ_STR(reply(se, "thank you"), "YOU'RE WELCOME");
    CHECK_EQ_STR(reply(se, "ok"), "WHY ONLY 'OK'");
    CHECK_EQ_STR(reply(se, "i am sorry"), "PLEASE DON'T APOLOGIZE");   /* SORRY, not I */
    CHECK_EQ_STR(reply(se, "i dont know"), "WHAT WOULD HELP YOU UNDERSTAND BETTER");
    CHECK_EQ_STR(reply(se, "ok i am not sad"), "WHAT ARE YOU THEN");   /* NOT kept */
    /* a real topic still outranks the SORRY opener */
    CHECK(strstr(reply(se, "i am sorry i hate my job"), "HATE") != NULL);

    /* WHY distinguishes a question turned on ELIZA from genuine introspection
     * (the I<->YOU substitution flips the pronoun), and handles rhetorical forms */
    CHECK(strstr(reply(se, "why do you ask"), "MATTER") != NULL);  /* deflect     */
    CHECK(strstr(reply(se, "why am i sad"), "SAD") != NULL);       /* introspect  */
    CHECK_EQ_STR(reply(se, "why not"), "WHY NOT INDEED");
    CHECK_EQ_STR(reply(se, "why me"), "DO YOU FEEL SINGLED OUT");
    CHECK(strstr(reply(se, "why dont you understand"), "DON'T UNDERSTAND") != NULL);

    /* modal verbs: a question about me deflects, a question about the user
     * reflects, advice-seeking is turned back, and obligation is challenged */
    CHECK(strstr(reply(se, "can you help me"), "I CAN HELP") != NULL);      /* deflect */
    CHECK(strstr(reply(se, "can i leave"), "DEPENDS ON YOU") != NULL);      /* reflect */
    CHECK(strstr(reply(se, "could you explain"), "I COULD EXPLAIN") != NULL);
    CHECK(strstr(reply(se, "would i be happier"), "WOULD BE HAPPIER") != NULL);
    CHECK_EQ_STR(reply(se, "should i leave"), "WHAT DO YOU THINK YOU SHOULD DO");
    CHECK_EQ_STR(reply(se, "i must be perfect"), "WHAT WOULD HAPPEN IF YOU DIDN'T");

    elz_session_destroy(se);
    elz_script_free(s);

    /* --- the French script: proves the engine is language-neutral and that
     * UTF-8 accents tokenise and fold case-insensitively (é/È, hyphens) --- */
    elz_script *fr = NULL;
    CHECK(elz_ext_load_script_file("scripts/doctor-fr.eliza", &fr, err, sizeof(err)) ==
          ELZ_OK);
    if (fr != NULL) {
        elz_session *fse = NULL;
        CHECK(elz_session_create(fr, &fse) == ELZ_OK);
        /* accented emotion, reflected: je->vous, suis->êtes */
        CHECK(strstr(reply(fse, "je suis tr\xc3\xa8s triste"), "TRISTE") != NULL);
        /* case-insensitive accent match: "M\xc3\xa8re" folds to the MÈRE keyword */
        CHECK(strstr(reply(fse, "ma M\xc3\x88re me manque"), "FAMILLE") != NULL);
        /* hyphenated word stays one token and matches the PEUT-\xc3\x8aTRE keyword */
        CHECK(strstr(reply(fse, "peut-\xc3\xaatre"), "S\xc3\x9bR") != NULL);
        elz_session_destroy(fse);
        elz_script_free(fr);
    }

    /* the extended French script adds vocabulary (TRAVAIL, SEUL, ÷ ligature...) */
    elz_script *efr = NULL;
    CHECK(elz_ext_load_script_file("scripts/doctor-extended-fr.eliza", &efr, err,
                                   sizeof(err)) == ELZ_OK);
    if (efr != NULL) {
        elz_session *es = NULL;
        CHECK(elz_session_create(efr, &es) == ELZ_OK);
        CHECK(strstr(reply(es, "mon travail me stresse"), "TRAVAIL") != NULL);
        CHECK(strstr(reply(es, "je me sens seul"), "SEUL") != NULL);
        elz_session_destroy(es);
        elz_script_free(efr);
    }

    TEST_REPORT("ext");
    return TEST_RESULT();
}
