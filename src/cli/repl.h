/* SPDX-License-Identifier: GPL-3.0-or-later */
/* repl.h — the read-eval-print loop (CLI-internal). */
#ifndef ELZ_CLI_REPL_H
#define ELZ_CLI_REPL_H

#include <stdio.h>

#include "eliza/eliza.h"

/* Run the conversation loop over `in`/`out` until EOF, /quit, or SIGTERM.
 * `script_label` describes the active script (shown by /script). Returns a
 * process exit code. */
int elz_cli_run(elz_session *session, const char *script_label, FILE *in, FILE *out);

#endif /* ELZ_CLI_REPL_H */
