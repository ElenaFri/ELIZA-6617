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

/* If `line` (already trimmed) is a slash-command, handle it (writing any output
 * to `out`) and return ELZ_CLI_HANDLED or ELZ_CLI_QUIT. Otherwise return
 * ELZ_CLI_NOT_COMMAND. `script_label` describes the active script (shown by
 * /script). */
elz_cli_cmd elz_cli_dispatch(const char *line, elz_session *session,
                             const char *script_label, FILE *out);

#endif /* ELZ_CLI_COMMANDS_H */
