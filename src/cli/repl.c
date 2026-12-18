/* SPDX-License-Identifier: GPL-3.0-or-later */
/* repl.c — the read-eval-print loop. See docs/07-roadmap.md (Milestone 4). */
#include "cli/repl.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "cli/commands.h"
#include "cli/signals.h"

/* Trim leading/trailing whitespace in place; returns a pointer into `s`. */
static char *trim(char *s)
{
    while (*s != '\0' && isspace((unsigned char)*s)) {
        s++;
    }
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) {
        end--;
    }
    *end = '\0';
    return s;
}

int elz_cli_run(elz_session *session, const char *script_label, FILE *in, FILE *out)
{
    char line[1024];
    elz_cli_flags flags = {0};

    for (;;) {
        if (elz_cli_sigterm) {
            fputs("\n", out);
            break;
        }

        fputs("\n> ", out);
        fflush(out);

        if (fgets(line, sizeof(line), in) == NULL) {
            if (elz_cli_sigterm) {
                fputs("\n", out);
                break;
            }
            if (elz_cli_sigint) {
                elz_cli_sigint = 0;
                clearerr(in);
                fputs(elz_cli_lang_is_ru(session) ? "\n(/quit для выхода)\n"
                      : elz_cli_lang_is_fr(session) ? "\n(/quit pour quitter)\n"
                                                    : "\n(use /quit to leave)\n",
                      out);
                continue;
            }
            fputs("\n", out); /* EOF (Ctrl-D) or read error */
            break;
        }

        char *text = trim(line);
        if (*text == '\0') {
            continue;
        }

        elz_cli_cmd cmd = elz_cli_dispatch(text, session, script_label, &flags, out);
        if (cmd == ELZ_CLI_QUIT) {
            break;
        }
        if (cmd == ELZ_CLI_HANDLED) {
            continue;
        }

        const char *reply = NULL;
        if (elz_session_respond(session, text, &reply) == ELZ_OK && reply != NULL) {
            fprintf(out, "%s\n", reply);
            if (flags.trace) {
                elz_cli_print_trace(session, out);
            }
            if (flags.debug) {
                elz_cli_print_debug(session, out);
            }
        }
    }

    return 0;
}
