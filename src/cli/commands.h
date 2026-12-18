/* SPDX-License-Identifier: GPL-3.0-or-later */
/* commands.h — slash-command handling for the REPL (CLI-internal). */
#ifndef ELZ_CLI_COMMANDS_H
#define ELZ_CLI_COMMANDS_H

#include <stdio.h>

#include "eliza/eliza.h"

typedef enum {
    ELZ_CLI_NOT_COMMAND, /* not a slash-command; send to ELIZA */
    ELZ_CLI_HANDLED,     /* command handled; continue the loop  */
    ELZ_CLI_QUIT         /* command asked to leave              */
} elz_cli_cmd;

/* Observability toggles owned by the REPL; /trace and /debug flip them, and the
 * REPL prints the matching report after each reply while they are on. */
typedef struct {
    int trace; /* show the rule-firing path after each reply  */
    int debug; /* show tokens + ranked keystack after a reply */
} elz_cli_flags;

/* If `line` (already trimmed) is a slash-command, handle it (writing any output
 * to `out`) and return ELZ_CLI_HANDLED or ELZ_CLI_QUIT. Otherwise return
 * ELZ_CLI_NOT_COMMAND. `script_label` describes the active script (shown by
 * /script and /rules); `flags` is toggled by /trace and /debug. */
elz_cli_cmd elz_cli_dispatch(const char *line, elz_session *session,
                             const char *script_label, elz_cli_flags *flags, FILE *out);

/* Print the last turn's rule-firing trace / low-level debug snapshot. Used by
 * the REPL after a reply when the corresponding flag is on. */
void elz_cli_print_trace(const elz_session *session, FILE *out);
void elz_cli_print_debug(const elz_session *session, FILE *out);

/* Non-zero if the active script declares French (via its (LANG ...) line), so
 * the terminal chrome (banner, startup hint) can match the session's language. */
int elz_cli_lang_is_fr(const elz_session *session);

#endif /* ELZ_CLI_COMMANDS_H */
