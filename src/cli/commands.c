/* SPDX-License-Identifier: GPL-3.0-or-later */
/* commands.c — slash-commands: /help /version /script /reset /quit. */
#include "cli/commands.h"

#include <stdio.h>
#include <string.h>

/* Does `line` begin with "/name" followed by end-of-string or whitespace? */
static int is_cmd(const char *line, const char *name)
{
    if (line[0] != '/') {
        return 0;
    }
    size_t n = strlen(name);
    if (strncmp(line + 1, name, n) != 0) {
        return 0;
    }
    char after = line[1 + n];
    return after == '\0' || after == ' ' || after == '\t';
}

static void print_help(FILE *out)
{
    fputs("Commands:\n"
          "  /help      show this help\n"
          "  /version   show the version\n"
          "  /script    show the active script\n"
          "  /reset     start the conversation over\n"
          "  /quit      leave ELIZA  (also: Ctrl-D)\n"
          "Anything else you type is sent to ELIZA.\n",
          out);
}

elz_cli_cmd elz_cli_dispatch(const char *line, elz_session *session,
                             const char *script_label, FILE *out)
{
    if (line == NULL || line[0] != '/') {
        return ELZ_CLI_NOT_COMMAND;
    }

    if (is_cmd(line, "help")) {
        print_help(out);
        return ELZ_CLI_HANDLED;
    }
    if (is_cmd(line, "quit") || is_cmd(line, "exit")) {
        fputs("Goodbye.\n", out);
        return ELZ_CLI_QUIT;
    }
    if (is_cmd(line, "version")) {
        fprintf(out, "%s\n", elz_version_string());
        return ELZ_CLI_HANDLED;
    }
    if (is_cmd(line, "script")) {
        fprintf(out, "Active script: %s\n",
                script_label != NULL ? script_label : "(unknown)");
        fprintf(out, "Opening line: %s\n", elz_session_greeting(session));
        return ELZ_CLI_HANDLED;
    }
    if (is_cmd(line, "reset")) {
        elz_session_reset(session);
        fputs("Conversation reset.\n", out);
        fprintf(out, "%s\n", elz_session_greeting(session));
        return ELZ_CLI_HANDLED;
    }

    fprintf(out, "Unknown command: %s  (try /help)\n", line);
    return ELZ_CLI_HANDLED;
}
