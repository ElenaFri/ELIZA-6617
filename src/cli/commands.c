/* SPDX-License-Identifier: GPL-3.0-or-later */
/* commands.c — slash-commands: /help /version /script /reset /quit and the
 * Milestone 5 observability set /trace /debug /rules /stats. */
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

/* The active script's language, for localising the CLI chrome. The engine is
 * language-neutral; a script opts in with a (LANG ...) line. */
int elz_cli_lang_is_fr(const elz_session *session)
{
    const char *l = elz_session_lang(session);
    return l != NULL && (l[0] == 'f' || l[0] == 'F');
}

static void print_help(const elz_session *session, FILE *out)
{
    if (elz_cli_lang_is_fr(session)) {
        fputs("Commandes\u00a0:\n"
              "  /help      afficher cette aide\n"
              "  /version   afficher la version\n"
              "  /script    afficher le script actif\n"
              "  /rules     lister les mots-clés du script actif\n"
              "  /stats     afficher les statistiques de la conversation\n"
              "  /trace     basculer l'affichage de la règle déclenchée\n"
              "  /debug     basculer l'affichage des tokens et de la pile\n"
              "  /reset     recommencer la conversation\n"
              "  /quit      quitter ELIZA  (aussi\u00a0: Ctrl-D)\n"
              "Tout autre texte que vous saisissez est envoyé à ELIZA.\n",
              out);
        return;
    }
    fputs("Commands:\n"
          "  /help      show this help\n"
          "  /version   show the version\n"
          "  /script    show the active script\n"
          "  /rules     list the active script's keywords\n"
          "  /stats     show conversation statistics\n"
          "  /trace     toggle showing the rule that fired for each reply\n"
          "  /debug     toggle showing tokens + keystack for each reply\n"
          "  /reset     start the conversation over\n"
          "  /quit      leave ELIZA  (also: Ctrl-D)\n"
          "Anything else you type is sent to ELIZA.\n",
          out);
}

void elz_cli_print_trace(const elz_session *session, FILE *out)
{
    const elz_trace *t = elz_session_trace(session);
    if (t == NULL) {
        return;
    }
    switch (t->path) {
    case ELZ_PATH_RULE:
        fprintf(out, "[trace] keyword %s (rank %d), decomposition #%d, reassembly #%d\n",
                t->keyword, t->rank, t->decomp, t->reasm);
        break;
    case ELZ_PATH_MEMORY:
        fprintf(out, "[trace] memory recall (no keyword this turn)\n");
        break;
    case ELZ_PATH_NONE:
        fprintf(out, "[trace] NONE fallback (no decomposition matched)\n");
        break;
    }
}

void elz_cli_print_debug(const elz_session *session, FILE *out)
{
    const char *words[16];
    int ranks[16];
    int total = elz_session_keystack(session, words, ranks, 16);
    int shown = total < 16 ? total : 16;

    fprintf(out, "[debug] tokens: %s\n", elz_session_last_tokens(session));
    fputs("[debug] keystack:", out);
    if (shown == 0) {
        fputs(" (none)", out);
    }
    for (int i = 0; i < shown; ++i) {
        fprintf(out, " %s(%d)", words[i], ranks[i]);
    }
    if (total > shown) {
        fprintf(out, " ... +%d", total - shown);
    }
    fputc('\n', out);
}

static void print_rules(const elz_session *session, const char *script_label, FILE *out)
{
    const elz_script *s = elz_session_script(session);
    int count = elz_script_keyword_count(s);
    fprintf(out, "Script: %s  (%d keywords)\n",
            script_label != NULL ? script_label : "(unknown)", count);
    for (int i = 0; i < count; ++i) {
        elz_keyword_info k;
        if (elz_script_keyword_info(s, i, &k) != 0) {
            continue;
        }
        fprintf(out, "  %-14s rank %-3d %2d rule(s)", k.word, k.rank, k.nrules);
        if (k.subst != NULL) {
            fprintf(out, "  -> %s", k.subst);
        }
        fputc('\n', out);
    }
}

static void print_stats(const elz_session *session, FILE *out)
{
    const elz_script *s = elz_session_script(session);
    fprintf(out, "turns: %lu   memory queued: %d   script keywords: %d\n",
            elz_session_turns(session), elz_session_memory_count(session),
            elz_script_keyword_count(s));
}

elz_cli_cmd elz_cli_dispatch(const char *line, elz_session *session,
                             const char *script_label, elz_cli_flags *flags, FILE *out)
{
    if (line == NULL || line[0] != '/') {
        return ELZ_CLI_NOT_COMMAND;
    }

    if (is_cmd(line, "help")) {
        print_help(session, out);
        return ELZ_CLI_HANDLED;
    }
    if (is_cmd(line, "quit") || is_cmd(line, "exit")) {
        const char *bye = elz_session_farewell(session);
        fprintf(out, "%s\n", (bye != NULL && bye[0] != '\0') ? bye : "Goodbye.");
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
    if (is_cmd(line, "rules")) {
        print_rules(session, script_label, out);
        return ELZ_CLI_HANDLED;
    }
    if (is_cmd(line, "stats")) {
        print_stats(session, out);
        return ELZ_CLI_HANDLED;
    }
    if (is_cmd(line, "trace")) {
        if (flags != NULL) {
            flags->trace = !flags->trace;
        }
        fprintf(out, "trace: %s\n", (flags != NULL && flags->trace) ? "on" : "off");
        return ELZ_CLI_HANDLED;
    }
    if (is_cmd(line, "debug")) {
        if (flags != NULL) {
            flags->debug = !flags->debug;
        }
        fprintf(out, "debug: %s\n", (flags != NULL && flags->debug) ? "on" : "off");
        return ELZ_CLI_HANDLED;
    }
    if (is_cmd(line, "reset")) {
        elz_session_reset(session);
        fputs(elz_cli_lang_is_fr(session) ? "Conversation réinitialisée.\n"
                                          : "Conversation reset.\n",
              out);
        fprintf(out, "%s\n", elz_session_greeting(session));
        return ELZ_CLI_HANDLED;
    }

    if (elz_cli_lang_is_fr(session)) {
        fprintf(out, "Commande inconnue\u00a0: %s  (essayez /help)\n", line);
    } else {
        fprintf(out, "Unknown command: %s  (try /help)\n", line);
    }
    return ELZ_CLI_HANDLED;
}
