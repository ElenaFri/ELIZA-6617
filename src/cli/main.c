/* SPDX-License-Identifier: GPL-3.0-or-later */
/* main.c — ELIZA 6617 terminal entry point (Milestone 4).
 *
 * Sets up the engine over the embedded DOCTOR script and runs an interactive
 * read-eval-print loop with slash-commands and clean signal handling. */
#include <stdio.h>
#include <string.h>

#include "eliza/eliza.h"

#include "core/embedded.h"

#include "cli/banner.h"
#include "cli/repl.h"
#include "cli/signals.h"

static int arg_is(const char *a, const char *s1, const char *s2)
{
    return strcmp(a, s1) == 0 || strcmp(a, s2) == 0;
}

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; ++i) {
        if (arg_is(argv[i], "-v", "--version")) {
            printf("%s\n", elz_version_string());
            return 0;
        }
        if (arg_is(argv[i], "-h", "--help")) {
            printf("usage: eliza [--version] [--help]\n\n"
                   "An interactive restoration of Weizenbaum's 1966 ELIZA.\n"
                   "Once running, type /help for in-session commands.\n");
            return 0;
        }
        fprintf(stderr, "eliza: unknown option '%s' (try --help)\n", argv[i]);
        return 2;
    }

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

    elz_cli_install_signals();

    elz_cli_print_banner(stdout);
    printf("%s\n", elz_version_string());
    printf("Type /help for commands, /quit to leave.\n\n");
    printf("%s\n", elz_session_greeting(session));

    int rc = elz_cli_run(session, stdin, stdout);

    elz_session_destroy(session);
    elz_script_free(script);
    return rc;
}
