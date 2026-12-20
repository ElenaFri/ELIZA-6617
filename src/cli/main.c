/* SPDX-License-Identifier: GPL-3.0-or-later */
/* main.c — ELIZA 6617 terminal entry point (Milestone 4).
 *
 * Sets up the engine over the embedded DOCTOR script and runs an interactive
 * read-eval-print loop with slash-commands and clean signal handling. */
#include <stdio.h>
#include <string.h>

#include "eliza/eliza.h"
#include "eliza/ext.h"

#include "core/embedded.h"

#include "cli/banner.h"
#include "cli/commands.h"
#include "cli/repl.h"
#include "cli/signals.h"

static int arg_is(const char *a, const char *s1, const char *s2)
{
    return strcmp(a, s1) == 0 || strcmp(a, s2) == 0;
}

int main(int argc, char **argv)
{
    const char *script_path = NULL;

    for (int i = 1; i < argc; ++i) {
        if (arg_is(argv[i], "-v", "--version")) {
            printf("%s\n", elz_version_string());
            return 0;
        }
        if (arg_is(argv[i], "-h", "--help")) {
            printf("usage: eliza [--script FILE] [--version] [--help]\n\n"
                   "An interactive restoration of Weizenbaum's 1966 ELIZA.\n"
                   "  --script FILE   load an external .eliza script instead of\n"
                   "                  the built-in DOCTOR\n\n"
                   "Once running, type /help for in-session commands.\n");
            return 0;
        }
        if (arg_is(argv[i], "-s", "--script")) {
            if (i + 1 >= argc) {
                fprintf(stderr, "eliza: --script requires a file path\n");
                return 2;
            }
            script_path = argv[++i];
            continue;
        }
        fprintf(stderr, "eliza: unknown option '%s' (try --help)\n", argv[i]);
        return 2;
    }

    elz_script *script = NULL;
    char err[256] = {0};
    elz_status st;
    if (script_path != NULL) {
        st = elz_ext_load_script_file(script_path, &script, err, sizeof(err));
    } else {
        size_t len = 0;
        const char *text = elz_core_builtin_doctor_text(&len);
        st = elz_script_parse(text, len, &script, err, sizeof(err));
    }
    if (st != ELZ_OK) {
        fprintf(stderr, "eliza: failed to load script: %s\n",
                err[0] != '\0' ? err : elz_status_string(st));
        return 1;
    }

    elz_session *session = NULL;
    if (elz_session_create(script, &session) != ELZ_OK) {
        fprintf(stderr, "eliza: out of memory\n");
        elz_script_free(script);
        return 1;
    }

    elz_cli_install_signals();

    int fr = elz_cli_lang_is_fr(session);
    int ru = elz_cli_lang_is_ru(session);
    elz_cli_print_banner(stdout, ru ? "ДОКТОР" : "DOCTOR",
                         ru ? "реконструкция программы ELIZA Джозефа Вейценбаума (1966)"
                         : fr ? "une reconstitution fidèle de l'ELIZA de Weizenbaum (1966)"
                              : "a faithful restoration of Weizenbaum's 1966 ELIZA");
    printf("%s\n", elz_version_string());
    if (script_path != NULL) {
        printf(ru ? "Сценарий: %s\n" : "Script: %s\n", script_path);
    }
    fputs(ru ? "Введите /help для списка команд, /quit для выхода.\n\n"
          : fr ? "Tapez /help pour voir les commandes, /quit pour quitter.\n\n"
               : "Type /help for commands, /quit to leave.\n\n",
          stdout);
    printf("%s\n", elz_session_greeting(session));

    const char *label =
        script_path != NULL ? script_path : "built-in DOCTOR (Weizenbaum, CACM 1966)";
    int rc = elz_cli_run(session, label, stdin, stdout);

    elz_session_destroy(session);
    elz_script_free(script);
    return rc;
}
