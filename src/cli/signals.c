/* SPDX-License-Identifier: GPL-3.0-or-later */
/* signals.c — Unix signal handling. See signals.h and docs/07-roadmap.md (M4). */
#define _POSIX_C_SOURCE 200809L

#include "cli/signals.h"

#include <signal.h>
#include <stddef.h>

volatile sig_atomic_t elz_cli_sigint = 0;
volatile sig_atomic_t elz_cli_sigterm = 0;

static void on_sigint(int sig)
{
    (void)sig;
    elz_cli_sigint = 1;
}

static void on_sigterm(int sig)
{
    (void)sig;
    elz_cli_sigterm = 1;
}

void elz_cli_install_signals(void)
{
    struct sigaction sa;
    sa.sa_flags = 0; /* no SA_RESTART: interrupt blocking reads */
    sigemptyset(&sa.sa_mask);

    sa.sa_handler = on_sigint;
    sigaction(SIGINT, &sa, NULL);

    sa.sa_handler = on_sigterm;
    sigaction(SIGTERM, &sa, NULL);
}
