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

    elz_session_destroy(se);
    elz_script_free(s);

    TEST_REPORT("ext");
    return TEST_RESULT();
}
