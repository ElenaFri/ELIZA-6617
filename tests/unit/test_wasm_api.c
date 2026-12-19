/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_wasm_api.c — native validation of the WebAssembly binding.
 *
 * The export attributes are wasm-only (#ifdef __wasm__), so the same C compiles
 * and runs natively. All browser-facing logic (commands + engine) goes through
 * elz_wasm_submit(), which returns a tagged-line protocol; we assert on it. */
#include "harness.h"

#include "wasm/wasm_api.h"

#include <string.h>

/* Write `msg` into the input buffer and submit it; returns the tagged output. */
static const char *submit(const char *msg)
{
    memcpy(elz_wasm_input_ptr(), msg, strlen(msg) + 1);
    return elz_wasm_submit((int)strlen(msg));
}

int main(void)
{
    /* startup screen carries version + greeting */
    const char *start = elz_wasm_startup();
    CHECK(strstr(start, "ELIZA 6617") != NULL);
    CHECK(strstr(start, "PROBLEM") != NULL);

    int cap = elz_wasm_input_cap();
    CHECK(elz_wasm_input_ptr() != NULL);
    CHECK(cap > 0);

    /* a sentence is answered by the engine, tagged "eliza" */
    CHECK(strstr(submit("Men are all alike."), "eliza\tIN WHAT WAY") != NULL);

    /* commands are handled in C */
    CHECK(strstr(submit("/help"), "Commands:") != NULL);
    CHECK(strstr(submit("/version"), "ELIZA 6617") != NULL);
    CHECK(strstr(submit("/script"), "DOCTOR") != NULL);
    CHECK(strstr(submit("/bogus"), "err\t") != NULL);
    CHECK(strstr(submit("/quit"), "close the tab") != NULL);
    CHECK(strstr(submit("/exit"), "close the tab") != NULL);

    /* command matching is whole-word: a trailing arg (space or tab) still
     * matches, but a longer token does not */
    CHECK(strstr(submit("/help me"), "Commands:") != NULL);
    CHECK(strstr(submit("/help\tme"), "Commands:") != NULL);
    CHECK(strstr(submit("/helpless"), "err\t") != NULL);

    /* surrounding whitespace (leading spaces/tabs, trailing spaces/newline/CR)
     * is trimmed before dispatch */
    CHECK(strstr(submit("  \t/version  \r\n"), "ELIZA 6617") != NULL);

    /* observability commands (same C path as the CLI) */
    CHECK(strstr(submit("/rules"), "keywords") != NULL);
    CHECK(strstr(submit("/stats"), "turns:") != NULL);
    CHECK(strstr(submit("/trace"), "trace: on") != NULL);
    CHECK(strstr(submit("/debug"), "debug: on") != NULL);
    /* with trace+debug on, a RULE reply carries the extra tagged lines */
    {
        const char *out = submit("men are all alike");
        CHECK(strstr(out, "eliza\t") != NULL);
        CHECK(strstr(out, "trace: keyword") != NULL);
        CHECK(strstr(out, "tokens:") != NULL);
        CHECK(strstr(out, "keystack:") != NULL);
    }
    /* NONE path: no keyword -> NONE trace + empty keystack */
    {
        const char *out = submit("zxqw");
        CHECK(strstr(out, "trace: NONE fallback") != NULL);
        CHECK(strstr(out, "(none)") != NULL);
    }
    /* MEMORY path: push via the MY memory keyword, then recall it */
    submit("my problem is hard");
    CHECK(strstr(submit("zxqw"), "trace: memory recall") != NULL);
    CHECK(strstr(submit("/trace"), "trace: off") != NULL);
    CHECK(strstr(submit("/debug"), "debug: off") != NULL);

    /* /reset emits a clear directive and restarts deterministic behaviour */
    CHECK(strstr(submit("/reset"), "clear") != NULL);
    CHECK(strstr(submit("Men are all alike."), "eliza\tIN WHAT WAY") != NULL);

    /* overlong / negative lengths are clamped, never overflow */
    CHECK(elz_wasm_submit(-5) != NULL);
    CHECK(elz_wasm_submit(1 << 20) != NULL);

    /* script switching: two versions x three languages = six embedded scripts */
    CHECK(elz_wasm_script_count() == 6);
    for (int i = 0; i < 6; i++) {
        CHECK(elz_wasm_script_name(i)[0] != '\0');
    }
    CHECK_EQ_STR(elz_wasm_script_name(99), "");
    CHECK_EQ_STR(elz_wasm_script_name(-1), "");
    /* language codes drive the page's language toggle */
    CHECK_EQ_STR(elz_wasm_script_lang(0), "en");
    CHECK_EQ_STR(elz_wasm_script_lang(1), "fr");
    CHECK_EQ_STR(elz_wasm_script_lang(3), "fr");
    CHECK_EQ_STR(elz_wasm_script_lang(4), "ru");
    CHECK_EQ_STR(elz_wasm_script_lang(5), "ru");
    CHECK_EQ_STR(elz_wasm_script_lang(99), "");
    /* each version shares one name across its three language entries */
    CHECK_EQ_STR(elz_wasm_script_name(0), elz_wasm_script_name(1));
    CHECK_EQ_STR(elz_wasm_script_name(0), elz_wasm_script_name(4));
    CHECK_EQ_STR(elz_wasm_script_name(2), elz_wasm_script_name(3));
    CHECK_EQ_STR(elz_wasm_script_name(2), elz_wasm_script_name(5));

    /* out-of-range selection is ignored (keeps the current script) */
    CHECK(strstr(elz_wasm_select_script(-1), "clear") != NULL);
    CHECK(strstr(elz_wasm_select_script(99), "clear") != NULL);

    CHECK(strstr(elz_wasm_select_script(2), "clear") != NULL); /* extended, en  */
    CHECK(strstr(submit("i feel lonely"), "LONELY") != NULL);  /* new keyword   */
    CHECK(strstr(submit("why?"), "I FEEL LONELY") != NULL);
    CHECK(strstr(elz_wasm_select_script(3), "clear") != NULL); /* extended, fr  */
    CHECK(strstr(submit("je suis tr\xc3\xa8s seul"), "SEUL") != NULL); /* new FR kw */
    CHECK(strstr(submit("pourquoi?"), "JE SUIS TR\xc3\x88S SEUL") != NULL);
    CHECK(strstr(elz_wasm_select_script(1), "clear") != NULL); /* DOCTOR, fr    */
    /* the command chrome follows the active script's language */
    CHECK(strstr(submit("/help"), "Commandes") != NULL);
    CHECK(strstr(submit("/bogus"), "inconnue") != NULL);
    CHECK(strstr(submit("je suis triste"), "TRISTE") != NULL);
    CHECK(strstr(elz_wasm_select_script(4), "ДОКТОР (1966)") != NULL); /* DOCTOR, ru */
    CHECK(strstr(submit("мне грустно"), "ГРУСТНО") != NULL);
    CHECK(strstr(submit("/script"), "ДОКТОР (1966)") != NULL);
    CHECK(strstr(submit("/help"), "Команды") != NULL);
    CHECK(strstr(submit("/bogus"), "Неизвестная") != NULL);
    CHECK(strstr(elz_wasm_select_script(5), "Расширенный сценарий") != NULL); /* extended, ru */
    CHECK(strstr(submit("я чувствую себя одиноко"), "ОДИНОК") != NULL);
    CHECK(strstr(submit("почему?"), "Я ЧУВСТВУЮ СЕБЯ ОДИНОКО") != NULL);
    CHECK(strstr(submit("я одинок"), "ОДИНОЧ") != NULL);
    CHECK(strstr(submit("я думаю о моей матери"), "СЕМЬЕ") != NULL);
    CHECK(strstr(submit("я думаю о моей сестре"), "СЕМЬЕ") != NULL);
    CHECK(strstr(submit("я думаю о моем ребенке"), "СЕМЬЕ") != NULL);
    CHECK(strstr(submit("о деньгах"), "ДЕНЬГ") != NULL);
    CHECK(strstr(submit("я часто думаю о любви"), "ЛЮБОВ") != NULL);
    CHECK(strstr(submit("я плохо спал"), "СПИТЕ") != NULL);
    CHECK(strstr(submit("я скучаю по школе"), "ШКОЛЕ") != NULL);
    CHECK(strstr(submit("/rules"), "ключевых слов") != NULL);
    CHECK(strstr(submit("/rules"), "ЗАПАСНОЙ ОТВЕТ") != NULL);
    CHECK(strstr(submit("/rules"), " keywords") == NULL);
    CHECK(strstr(submit("/stats"), "число ходов") != NULL);
    CHECK(strstr(submit("/stats"), "turns:") == NULL);
    CHECK(strstr(submit("/trace"), "Трассировка: включена") != NULL);
    CHECK(strstr(submit("/debug"), "Отладка: включена") != NULL);
    const char *ru_debug = submit("мне грустно");
    CHECK(strstr(ru_debug, "трассировка:") != NULL);
    CHECK(strstr(ru_debug, "стек ключевых слов") != NULL);
    submit("/trace");
    submit("/debug");
    elz_wasm_select_script(0);                                 /* DOCTOR, en    */
    CHECK(strstr(submit("i feel lonely"), "LONELY") == NULL);  /* no such kw     */

    /* low-level helpers are also part of the binding */
    CHECK(strstr(elz_wasm_version(), "ELIZA 6617") != NULL);
    CHECK(strstr(elz_wasm_doctor_script(), "HOW DO YOU DO") != NULL);
    CHECK(strstr(elz_wasm_greeting(), "PROBLEM") != NULL);

    elz_wasm_reset();
    const char *low = submit("zzzzz nothing here"); /* exercises engine fallback */
    CHECK(low != NULL);

    const char *msg2 = "Men are all alike.";
    memcpy(elz_wasm_input_ptr(), msg2, strlen(msg2) + 1);
    CHECK_EQ_STR(elz_wasm_respond((int)strlen(msg2)), "IN WHAT WAY");
    CHECK(elz_wasm_respond(-1) != NULL);
    CHECK(elz_wasm_respond(1 << 20) != NULL);

    elz_wasm_internal_teardown();

    TEST_REPORT("wasm_api");
    return TEST_RESULT();
}
