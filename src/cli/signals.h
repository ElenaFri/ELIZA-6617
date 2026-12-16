/* SPDX-License-Identifier: GPL-3.0-or-later */
/* signals.h — Unix signal handling for the REPL (CLI-internal). */
#ifndef ELZ_CLI_SIGNALS_H
#define ELZ_CLI_SIGNALS_H

#include <signal.h>

/* Set by the handlers; polled by the REPL loop. */
extern volatile sig_atomic_t elz_cli_sigint;
extern volatile sig_atomic_t elz_cli_sigterm;

/* Install handlers for SIGINT and SIGTERM (no SA_RESTART, so a blocking read
 * returns when a signal arrives). */
void elz_cli_install_signals(void);

#endif /* ELZ_CLI_SIGNALS_H */
