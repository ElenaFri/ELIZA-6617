/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_commands.c — unit tests for the REPL slash-command dispatcher. */
#define _POSIX_C_SOURCE 200809L

#include "harness.h"

#include "cli/commands.h"
#include "eliza/eliza.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    const char *script_text = "(HELLO THERE)(KK 3 ((0) (M)))(NONE ((0) (X)))()";
    elz_script *s = NULL;
    CHECK(elz_script_parse(script_text, strlen(script_text), &s, NULL, 0) == ELZ_OK);
    elz_session *se = NULL;
    CHECK(elz_session_create(s, &se) == ELZ_OK);

    char *buf = NULL;
    size_t n = 0;
    FILE *f = open_memstream(&buf, &n);
    CHECK(f != NULL);
    elz_cli_flags flags = {0};

    /* classification */
    CHECK(elz_cli_dispatch("hello there", se, "demo", &flags, f) == ELZ_CLI_NOT_COMMAND);
    CHECK(elz_cli_dispatch("/help", se, "demo", &flags, f) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/version", se, "demo", &flags, f) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/script", se, "demo", &flags, f) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/rules", se, "demo", &flags, f) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/stats", se, "demo", &flags, f) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/reset", se, "demo", &flags, f) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/bogus", se, "demo", &flags, f) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/quit", se, "demo", &flags, f) == ELZ_CLI_QUIT);
    CHECK(elz_cli_dispatch("/exit", se, "demo", &flags, f) == ELZ_CLI_QUIT);

    /* a near-miss is not a command (prefix must be a whole word) */
    CHECK(elz_cli_dispatch("/helpme", se, "demo", &flags, f) == ELZ_CLI_HANDLED);

    /* /trace and /debug toggle their flag */
    CHECK(flags.trace == 0);
    CHECK(elz_cli_dispatch("/trace", se, "demo", &flags, f) == ELZ_CLI_HANDLED);
    CHECK(flags.trace == 1);
    CHECK(elz_cli_dispatch("/trace", se, "demo", &flags, f) == ELZ_CLI_HANDLED);
    CHECK(flags.trace == 0);
    CHECK(elz_cli_dispatch("/debug", se, "demo", &flags, f) == ELZ_CLI_HANDLED);
    CHECK(flags.debug == 1);

    /* exercise the trace/debug reporters on a real reply */
    const char *reply = NULL;
    CHECK(elz_session_respond(se, "kk", &reply) == ELZ_OK);
    elz_cli_print_trace(se, f);
    elz_cli_print_debug(se, f);

    fflush(f);

    /* content checks */
    CHECK(strstr(buf, "ELIZA 6617") != NULL); /* /version */
    CHECK(strstr(buf, "/help") != NULL);       /* help lists commands */
    CHECK(strstr(buf, "HELLO THERE") != NULL); /* /script + /reset show greeting */
    CHECK(strstr(buf, "demo") != NULL);         /* /script shows the active label */
    CHECK(strstr(buf, "Unknown command") != NULL);
    CHECK(strstr(buf, "keywords") != NULL);     /* /rules header       */
    CHECK(strstr(buf, "KK") != NULL);           /* /rules lists keyword */
    CHECK(strstr(buf, "turns:") != NULL);       /* /stats              */
    CHECK(strstr(buf, "trace: on") != NULL);
    CHECK(strstr(buf, "debug: on") != NULL);
    CHECK(strstr(buf, "[trace] keyword KK") != NULL); /* reporter: rule fired */
    CHECK(strstr(buf, "[debug] tokens: KK") != NULL);

    fclose(f);
    free(buf);

    elz_session_destroy(se);
    elz_script_free(s);

    TEST_REPORT("commands");
    return TEST_RESULT();
}
