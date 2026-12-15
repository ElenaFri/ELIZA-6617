/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_engine.c — end-to-end engine tests against the embedded DOCTOR script.
 *
 * The headline check reproduces Weizenbaum's published CACM 1966 conversation
 * byte-for-byte (the fidelity gate; see docs/01-eliza-engine.md §9,
 * docs/05-testing.md §3). */
#include "harness.h"

#include "eliza/eliza.h"

#include "core/embedded.h"

#include <stdio.h>
#include <string.h>

static const char *CACM[][2] = {
    {"Men are all alike.", "IN WHAT WAY"},
    {"They're always bugging us about something or other.",
     "CAN YOU THINK OF A SPECIFIC EXAMPLE"},
    {"Well, my boyfriend made me come here.", "YOUR BOYFRIEND MADE YOU COME HERE"},
    {"He says I'm depressed much of the time.", "I AM SORRY TO HEAR YOU ARE DEPRESSED"},
    {"It's true. I am unhappy.",
     "DO YOU THINK COMING HERE WILL HELP YOU NOT TO BE UNHAPPY"},
    {"I need some help, that much seems certain.",
     "WHAT WOULD IT MEAN TO YOU IF YOU GOT SOME HELP"},
    {"Perhaps I could learn to get along with my mother.",
     "TELL ME MORE ABOUT YOUR FAMILY"},
    {"My mother takes care of me.", "WHO ELSE IN YOUR FAMILY TAKES CARE OF YOU"},
    {"My father.", "YOUR FATHER"},
    {"You are like my father in some ways.", "WHAT RESEMBLANCE DO YOU SEE"},
    {"You are not very aggressive but I think you don't want me to notice that.",
     "WHAT MAKES YOU THINK I AM NOT VERY AGGRESSIVE"},
    {"You don't argue with me.", "WHY DO YOU THINK I DON'T ARGUE WITH YOU"},
    {"You are afraid of me.", "DOES IT PLEASE YOU TO BELIEVE I AM AFRAID OF YOU"},
    {"My father is afraid of everybody.",
     "WHAT ELSE COMES TO MIND WHEN YOU THINK OF YOUR FATHER"},
    {"Bullies.",
     "DOES THAT HAVE ANYTHING TO DO WITH THE FACT THAT YOUR BOYFRIEND MADE YOU COME HERE"},
};

int main(void)
{
    size_t len = 0;
    const char *text = elz_core_builtin_doctor_text(&len);

    char err[128] = {0};
    elz_script *script = NULL;
    elz_status st = elz_script_parse(text, len, &script, err, sizeof(err));
    if (st != ELZ_OK) {
        fprintf(stderr, "  parse failed: %s (%s)\n", elz_status_string(st), err);
        CHECK(st == ELZ_OK);
        TEST_REPORT("engine");
        return TEST_RESULT();
    }
    CHECK(script != NULL);

    elz_session *se = NULL;
    CHECK(elz_session_create(script, &se) == ELZ_OK);
    CHECK(strstr(elz_session_greeting(se), "PROBLEM") != NULL);

    int turns = (int)(sizeof(CACM) / sizeof(CACM[0]));
    for (int i = 0; i < turns; ++i) {
        const char *reply = NULL;
        st = elz_session_respond(se, CACM[i][0], &reply);
        CHECK(st == ELZ_OK);
        if (reply == NULL || strcmp(reply, CACM[i][1]) != 0) {
            fprintf(stderr, "  turn %d\n    in : %s\n    want: %s\n    got : %s\n", i + 1,
                    CACM[i][0], CACM[i][1], reply ? reply : "(null)");
        }
        CHECK(reply != NULL && strcmp(reply, CACM[i][1]) == 0);
    }

    /* Empty / unknown input is handled without crashing. */
    const char *reply = NULL;
    CHECK(elz_session_respond(se, "", &reply) == ELZ_OK);
    CHECK(reply != NULL);

    /* Reset restores deterministic behaviour from the top. */
    elz_session_reset(se);
    CHECK(elz_session_respond(se, CACM[0][0], &reply) == ELZ_OK);
    CHECK(reply != NULL && strcmp(reply, CACM[0][1]) == 0);

    elz_session_destroy(se);
    elz_script_free(script);

    TEST_REPORT("engine");
    return TEST_RESULT();
}
