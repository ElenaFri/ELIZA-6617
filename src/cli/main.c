/* SPDX-License-Identifier: GPL-3.0-or-later */
/* main.c — ELIZA 6617 terminal entry point.
 *
 * Milestone 2: a minimal engine-backed read-eval-print loop over the embedded
 * DOCTOR script. The polished retro interface, slash-commands, and signal
 * handling arrive in Milestone 4. */
#include <stdio.h>

#include "eliza/eliza.h"

#include "core/embedded.h"

#include "cli/banner.h"

int main(void)
{
    size_t len = 0;
    const char *text = elz_core_builtin_doctor_text(&len);

    elz_script *script = NULL;
    char err[128] = {0};
    if (elz_script_parse(text, len, &script, err, sizeof(err)) != ELZ_OK) {
        fprintf(stderr, "eliza: failed to load script: %s\n", err);
        return 1;
    }

    elz_session *session = NULL;
    if (elz_session_create(script, &session) != ELZ_OK) {
        fprintf(stderr, "eliza: out of memory\n");
        elz_script_free(script);
        return 1;
    }

    elz_cli_print_banner(stdout);
    printf("%s\n\n", elz_version_string());
    printf("%s\n", elz_session_greeting(session));

    char line[1024];
    for (;;) {
        fputs("\n> ", stdout);
        fflush(stdout);
        if (fgets(line, sizeof(line), stdin) == NULL) {
            fputs("\n", stdout);
            break;
        }
        const char *reply = NULL;
        if (elz_session_respond(session, line, &reply) == ELZ_OK && reply != NULL) {
            printf("%s\n", reply);
        }
    }

    elz_session_destroy(session);
    elz_script_free(script);
    return 0;
}
