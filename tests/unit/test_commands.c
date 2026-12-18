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
    CHECK(strstr(buf, "Goodbye.") != NULL);     /* /quit default farewell          */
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

    /* a script with no (GOODBYE ...) line exposes no farewell; NULL-safe too */
    CHECK(elz_session_farewell(se) == NULL);
    CHECK(elz_session_farewell(NULL) == NULL);
    CHECK(elz_session_lang(se) == NULL);  /* script above has no (LANG ...) */
    CHECK(elz_cli_lang_is_fr(se) == 0);   /* -> English chrome             */

    elz_session_destroy(se);
    elz_script_free(s);

    /* a script that defines (GOODBYE ...) drives the /quit line instead of the
     * hardcoded default --- this is how the French scripts say "AU REVOIR." */
    const char *bye_text = "(HI)(GOODBYE SEE YOU SOON)(NONE ((0) (X)))()";
    elz_script *bs = NULL;
    CHECK(elz_script_parse(bye_text, strlen(bye_text), &bs, NULL, 0) == ELZ_OK);
    elz_session *bse = NULL;
    CHECK(elz_session_create(bs, &bse) == ELZ_OK);
    CHECK_EQ_STR(elz_session_farewell(bse), "SEE YOU SOON");

    char *bb = NULL;
    size_t bn = 0;
    FILE *bf = open_memstream(&bb, &bn);
    CHECK(bf != NULL);
    CHECK(elz_cli_dispatch("/quit", bse, "demo", &flags, bf) == ELZ_CLI_QUIT);
    fflush(bf);
    CHECK(strstr(bb, "SEE YOU SOON") != NULL);  /* script farewell, not "Goodbye." */
    CHECK(strstr(bb, "Goodbye.") == NULL);
    fclose(bf);
    free(bb);
    elz_session_destroy(bse);
    elz_script_free(bs);

    /* an empty (GOODBYE) yields "" and still falls back to the default line */
    const char *empty_text = "(HI)(GOODBYE)(NONE ((0) (X)))()";
    elz_script *es = NULL;
    CHECK(elz_script_parse(empty_text, strlen(empty_text), &es, NULL, 0) == ELZ_OK);
    elz_session *ese = NULL;
    CHECK(elz_session_create(es, &ese) == ELZ_OK);
    CHECK_EQ_STR(elz_session_farewell(ese), "");

    char *eb = NULL;
    size_t en2 = 0;
    FILE *ef = open_memstream(&eb, &en2);
    CHECK(ef != NULL);
    CHECK(elz_cli_dispatch("/quit", ese, "demo", &flags, ef) == ELZ_CLI_QUIT);
    fflush(ef);
    CHECK(strstr(eb, "Goodbye.") != NULL); /* empty farewell -> default */
    fclose(ef);
    free(eb);
    elz_session_destroy(ese);
    elz_script_free(es);

    /* a (LANG fr) script switches the CLI chrome to French (help/reset/unknown) */
    CHECK(elz_session_lang(NULL) == NULL); /* NULL-safe */
    const char *fr_text = "(BONJOUR)(LANG FR)(NONE ((0) (X)))()";
    elz_script *frs = NULL;
    CHECK(elz_script_parse(fr_text, strlen(fr_text), &frs, NULL, 0) == ELZ_OK);
    elz_session *frse = NULL;
    CHECK(elz_session_create(frs, &frse) == ELZ_OK);
    CHECK_EQ_STR(elz_session_lang(frse), "FR"); /* script atoms fold to upper case */
    CHECK(elz_cli_lang_is_fr(frse) == 1);

    char *fb = NULL;
    size_t fnn = 0;
    FILE *ff = open_memstream(&fb, &fnn);
    CHECK(ff != NULL);
    CHECK(elz_cli_dispatch("/help", frse, "demo", &flags, ff) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/reset", frse, "demo", &flags, ff) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/nope", frse, "demo", &flags, ff) == ELZ_CLI_HANDLED);
    fflush(ff);
    CHECK(strstr(fb, "Commandes") != NULL); /* FR /help   */
    CHECK(strstr(fb, "initialis") != NULL); /* FR /reset  */
    CHECK(strstr(fb, "inconnue") != NULL);  /* FR unknown */
    fclose(ff);
    free(fb);
    elz_session_destroy(frse);
    elz_script_free(frs);

    /* Russian language metadata localises terminal command chrome. */
    const char *ru_text = "(ПРИВЕТ)(LANG RU)(NONE ((0) (X)))()";
    elz_script *rus = NULL;
    CHECK(elz_script_parse(ru_text, strlen(ru_text), &rus, NULL, 0) == ELZ_OK);
    elz_session *ruse = NULL;
    CHECK(elz_session_create(rus, &ruse) == ELZ_OK);
    char *rb = NULL;
    size_t rn = 0;
    FILE *rf = open_memstream(&rb, &rn);
    CHECK(rf != NULL);
    flags.trace = 0;
    flags.debug = 0;
    CHECK(elz_cli_dispatch("/help", ruse, "demo", &flags, rf) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/reset", ruse, "demo", &flags, rf) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/script", ruse, "demo", &flags, rf) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/rules", ruse, "demo", &flags, rf) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/stats", ruse, "demo", &flags, rf) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/trace", ruse, "demo", &flags, rf) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/debug", ruse, "demo", &flags, rf) == ELZ_CLI_HANDLED);
    const char *ru_reply = NULL;
    CHECK(elz_session_respond(ruse, "привет", &ru_reply) == ELZ_OK);
    elz_cli_print_trace(ruse, rf);
    elz_cli_print_debug(ruse, rf);
    CHECK(elz_cli_dispatch("/nope", ruse, "demo", &flags, rf) == ELZ_CLI_HANDLED);
    CHECK(elz_cli_dispatch("/quit", ruse, "demo", &flags, rf) == ELZ_CLI_QUIT);
    fflush(rf);
    CHECK(strstr(rb, "Команды") != NULL);
    CHECK(strstr(rb, "заново") != NULL);
    CHECK(strstr(rb, "Неизвестная команда") != NULL);
    CHECK(strstr(rb, "Активный сценарий") != NULL);
    CHECK(strstr(rb, "Число ключевых слов") != NULL);
    CHECK(strstr(rb, "ЗАПАСНОЙ ОТВЕТ") != NULL);
    CHECK(strstr(rb, "Число ходов") != NULL);
    CHECK(strstr(rb, "Трассировка: включена") != NULL);
    CHECK(strstr(rb, "Отладка: включена") != NULL);
    CHECK(strstr(rb, "[трассировка]") != NULL);
    CHECK(strstr(rb, "[отладка] слова") != NULL);
    CHECK(strstr(rb, "keywords") == NULL);
    CHECK(strstr(rb, "turns:") == NULL);
    CHECK(strstr(rb, "До свидания.") != NULL);
    fclose(rf);
    free(rb);
    elz_session_destroy(ruse);
    elz_script_free(rus);

    TEST_REPORT("commands");
    return TEST_RESULT();
}
