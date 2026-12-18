/* SPDX-License-Identifier: GPL-3.0-or-later */
/* wasm_api.c — WebAssembly binding for the web page. See docs/08-webassembly.md.
 *
 * All application logic lives here in C: elz_wasm_submit() decides whether a line
 * is a slash-command or a sentence, runs the engine, and returns the lines to
 * display as a tiny tagged protocol ("tag\ttext\n", plus a bare "clear\n"
 * directive). The browser's JavaScript is only a dumb renderer + DOM shell.
 *
 * The browser has no filesystem, so instead of loading script files we embed a
 * small fixed set of scripts and let the page switch between them. */
#include <stddef.h>
#include <string.h>

#include "eliza/eliza.h"

#include "core/embedded.h"
#include "wasm/wasm_api.h"

#ifdef __wasm__
#define WASM_API(name) __attribute__((export_name(#name), visibility("default")))
#else
#define WASM_API(name)
#endif

#define ELZ_WASM_INPUT_CAP ((size_t)1024)
#define ELZ_WASM_OUT_CAP ((size_t)32768) /* full /rules dump for the larger scripts */
#define ELZ_WASM_NSCRIPTS 6

/* Extra scripts embedded by the build (scripts_*_embedded.c). */
extern const unsigned char elz_wasm_extended_script[];
extern const size_t elz_wasm_extended_script_len;
extern const unsigned char elz_wasm_french_script[];
extern const size_t elz_wasm_french_script_len;
extern const unsigned char elz_wasm_extended_fr_script[];
extern const size_t elz_wasm_extended_fr_script_len;
extern const unsigned char elz_wasm_russian_script[];
extern const size_t elz_wasm_russian_script_len;
extern const unsigned char elz_wasm_extended_ru_script[];
extern const size_t elz_wasm_extended_ru_script_len;

/* Two versions x three languages; names identify the version, while language
 * codes drive the page's independent language toggle. */
static const char *const g_names[ELZ_WASM_NSCRIPTS] = {
    "DOCTOR (1966)",
    "DOCTOR (1966)",
    "Extended vocabulary",
    "Extended vocabulary",
    "DOCTOR (1966)",
    "Extended vocabulary",
};
static const char *const g_langs[ELZ_WASM_NSCRIPTS] = {"en", "fr", "en", "fr", "ru", "ru"};

static char g_input[ELZ_WASM_INPUT_CAP];
static char g_out[ELZ_WASM_OUT_CAP];
static elz_script *g_script[ELZ_WASM_NSCRIPTS];
static elz_session *g_session[ELZ_WASM_NSCRIPTS];
static int g_current;
static int g_inited;
static int g_trace; /* /trace: append the firing rule after each reply   */
static int g_debug; /* /debug: append tokens + keystack after each reply */

/* User-facing chrome follows the active script language. Columns are en, fr,
 * ru; slash-command names stay literal. Introspection details are localized for
 * Russian while retaining their English labels in the other interfaces. */
enum {
    MSG_TYPE_HELP,
    MSG_HELP,
    MSG_HELP2,
    MSG_RESET,
    MSG_QUIT,
    MSG_UNKNOWN,
    MSG__COUNT
};
static const char *const g_msg[3][MSG__COUNT] = {
    {
        "Type /help for commands.",
        "Commands: /help /version /script /rules /stats /trace /debug /reset /quit",
        "Anything else you type is sent to ELIZA.",
        "(conversation reset)",
        "There's nowhere to go in a browser - just close the tab. :)",
        "Unknown command (try /help)",
    },
    {
        "Tapez /help pour voir les commandes.",
        "Commandes\u00a0: /help /version /script /rules /stats /trace /debug /reset /quit",
        "Tout autre texte que vous saisissez est envoyé à ELIZA.",
        "(conversation réinitialisée)",
        "Rien à quitter dans un navigateur — fermez simplement l'onglet. :)",
        "Commande inconnue (essayez /help)",
    },
    {
        "Введите /help для списка команд.",
        "Команды: /help /version /script /rules /stats /trace /debug /reset /quit",
        "Любой другой текст будет отправлен ЭЛИЗЕ.",
        "(разговор начат заново)",
        "В браузере выходить некуда — просто закройте вкладку. :)",
        "Неизвестная команда (попробуйте /help)",
    },
};

/* The localised chrome string `id` for the active script's language. */
static int lang_is_ru(void)
{
    return g_langs[g_current][0] == 'r';
}

static const char *msg(int id)
{
    const char *lang = g_langs[g_current];
    int column = lang[0] == 'f' ? 1 : lang_is_ru() ? 2 : 0;
    return g_msg[column][id];
}

static const char *script_display_name(void)
{
    const char *lang = g_langs[g_current];
    if (lang[0] == 'r') {
        return g_current == 4 ? "ДОКТОР (1966)" : "Расширенный сценарий";
    }
    if (lang[0] == 'f' && (g_current == 2 || g_current == 3)) {
        return "Vocabulaire enrichi";
    }
    return g_names[g_current];
}

static const char *display_keyword(const char *word)
{
    return lang_is_ru() && strcmp(word, "NONE") == 0 ? "ЗАПАСНОЙ ОТВЕТ" : word;
}

static void script_text(int id, const char **text, size_t *len)
{
    if (id == 1) { /* DOCTOR, fr */
        *text = (const char *)elz_wasm_french_script;
        *len = elz_wasm_french_script_len;
    } else if (id == 2) { /* extended, en */
        *text = (const char *)elz_wasm_extended_script;
        *len = elz_wasm_extended_script_len;
    } else if (id == 3) { /* extended, fr */
        *text = (const char *)elz_wasm_extended_fr_script;
        *len = elz_wasm_extended_fr_script_len;
    } else if (id == 4) { /* DOCTOR, ru */
        *text = (const char *)elz_wasm_russian_script;
        *len = elz_wasm_russian_script_len;
    } else if (id == 5) { /* extended, ru */
        *text = (const char *)elz_wasm_extended_ru_script;
        *len = elz_wasm_extended_ru_script_len;
    } else { /* DOCTOR, en (core) */
        *text = elz_core_builtin_doctor_text(len);
    }
}

/* Parse every embedded script once and create a session for each. */
static elz_session *ensure_init(void)
{
    if (!g_inited) {
        g_inited = 1;
        for (int i = 0; i < ELZ_WASM_NSCRIPTS; ++i) {
            const char *text = NULL;
            size_t len = 0;
            script_text(i, &text, &len);
            if (elz_script_parse(text, len, &g_script[i], NULL, 0) == ELZ_OK) {
                elz_session_create(g_script[i], &g_session[i]);
            }
        }
    }
    return g_session[g_current];
}

/* --- tagged output helpers --- */

static size_t out_append(size_t pos, const char *s)
{
    while (*s != '\0' && pos < ELZ_WASM_OUT_CAP - 1) {
        g_out[pos++] = *s++;
    }
    return pos;
}

static size_t out_line(size_t pos, const char *tag, const char *text)
{
    pos = out_append(pos, tag);
    if (pos < ELZ_WASM_OUT_CAP - 1) {
        g_out[pos++] = '\t';
    }
    pos = out_append(pos, text);
    if (pos < ELZ_WASM_OUT_CAP - 1) {
        g_out[pos++] = '\n';
    }
    return pos;
}

/* Does `line` begin with "/name" as a whole word? */
static int cmd_is(const char *line, const char *name)
{
    if (line[0] != '/') {
        return 0;
    }
    const char *a = line + 1;
    for (const char *b = name; *b != '\0'; ++a, ++b) {
        if (*a != *b) {
            return 0;
        }
    }
    return *a == '\0' || *a == ' ' || *a == '\t';
}

/* --- introspection output (/rules /stats /trace /debug), stdio-free --- */

static size_t out_int(size_t pos, long v)
{
    char tmp[24];
    int n = 0;
    if (v < 0) {
        if (pos < ELZ_WASM_OUT_CAP - 1) {
            g_out[pos++] = '-';
        }
        v = -v;
    }
    do {
        tmp[n++] = (char)('0' + (v % 10));
        v /= 10;
    } while (v != 0 && n < (int)sizeof(tmp));
    while (n > 0 && pos < ELZ_WASM_OUT_CAP - 1) {
        g_out[pos++] = tmp[--n];
    }
    return pos;
}

static size_t out_sys(size_t pos) /* a "sys\t" line prefix */
{
    pos = out_append(pos, "sys");
    if (pos < ELZ_WASM_OUT_CAP - 1) {
        g_out[pos++] = '\t';
    }
    return pos;
}

static size_t out_nl(size_t pos)
{
    if (pos < ELZ_WASM_OUT_CAP - 1) {
        g_out[pos++] = '\n';
    }
    return pos;
}

static size_t out_trace(size_t pos, const elz_session *s)
{
    const elz_trace *t = elz_session_trace(s);
    if (t == NULL) {
        return pos;
    }
    if (lang_is_ru()) {
        pos = out_sys(pos);
        if (t->path == ELZ_PATH_RULE) {
            pos = out_append(pos, "трассировка: ключевое слово ");
            pos = out_append(pos, t->keyword);
            pos = out_append(pos, " (приоритет ");
            pos = out_int(pos, t->rank);
            pos = out_append(pos, "), схема разбора #");
            pos = out_int(pos, t->decomp);
            pos = out_append(pos, ", ответ #");
            pos = out_int(pos, t->reasm);
        } else if (t->path == ELZ_PATH_MEMORY) {
            pos = out_append(pos, "трассировка: извлечено сохранённое высказывание");
        } else {
            pos = out_append(pos, "трассировка: запасной ответ, совпадений не найдено");
        }
        return out_nl(pos);
    }
    pos = out_sys(pos);
    if (t->path == ELZ_PATH_RULE) {
        pos = out_append(pos, "trace: keyword ");
        pos = out_append(pos, t->keyword);
        pos = out_append(pos, " (rank ");
        pos = out_int(pos, t->rank);
        pos = out_append(pos, "), decomp #");
        pos = out_int(pos, t->decomp);
        pos = out_append(pos, ", reasm #");
        pos = out_int(pos, t->reasm);
    } else if (t->path == ELZ_PATH_MEMORY) {
        pos = out_append(pos, "trace: memory recall (no keyword)");
    } else {
        pos = out_append(pos, "trace: NONE fallback");
    }
    return out_nl(pos);
}

static size_t out_debug(size_t pos, const elz_session *s)
{
    if (lang_is_ru()) {
        pos = out_sys(pos);
        pos = out_append(pos, "слова: ");
        pos = out_append(pos, elz_session_last_tokens(s));
        pos = out_nl(pos);

        pos = out_sys(pos);
        pos = out_append(pos, "стек ключевых слов:");
        const char *words[16];
        int ranks[16];
        int total = elz_session_keystack(s, words, ranks, 16);
        int shown = total < 16 ? total : 16;
        if (shown == 0) {
            pos = out_append(pos, " (пусто)");
        }
        for (int i = 0; i < shown; ++i) {
            pos = out_append(pos, " ");
            pos = out_append(pos, words[i]);
            pos = out_append(pos, "(");
            pos = out_int(pos, ranks[i]);
            pos = out_append(pos, ")");
        }
        if (total > shown) {
            pos = out_append(pos, " … ещё ");
            pos = out_int(pos, total - shown);
        }
        return out_nl(pos);
    }
    pos = out_sys(pos);
    pos = out_append(pos, "tokens: ");
    pos = out_append(pos, elz_session_last_tokens(s));
    pos = out_nl(pos);

    pos = out_sys(pos);
    pos = out_append(pos, "keystack:");
    const char *w[16];
    int r[16];
    int total = elz_session_keystack(s, w, r, 16);
    int shown = total < 16 ? total : 16;
    if (shown == 0) {
        pos = out_append(pos, " (none)");
    }
    for (int i = 0; i < shown; ++i) {
        pos = out_append(pos, " ");
        pos = out_append(pos, w[i]);
        pos = out_append(pos, "(");
        pos = out_int(pos, r[i]);
        pos = out_append(pos, ")");
    }
    return out_nl(pos);
}

static size_t out_stats(size_t pos, const elz_session *s)
{
    if (lang_is_ru()) {
        pos = out_sys(pos);
        pos = out_append(pos, "число ходов: ");
        pos = out_int(pos, (long)elz_session_turns(s));
        pos = out_append(pos, "; элементов в очереди памяти: ");
        pos = out_int(pos, elz_session_memory_count(s));
        pos = out_append(pos, "; ключевых слов: ");
        pos = out_int(pos, elz_script_keyword_count(g_script[g_current]));
        return out_nl(pos);
    }
    pos = out_sys(pos);
    pos = out_append(pos, "turns: ");
    pos = out_int(pos, (long)elz_session_turns(s));
    pos = out_append(pos, "   memory queued: ");
    pos = out_int(pos, elz_session_memory_count(s));
    pos = out_append(pos, "   script keywords: ");
    pos = out_int(pos, elz_script_keyword_count(g_script[g_current]));
    return out_nl(pos);
}

static size_t out_rules(size_t pos)
{
    const elz_script *sc = g_script[g_current];
    int count = elz_script_keyword_count(sc);
    pos = out_sys(pos);
    pos = out_append(pos, script_display_name());
    if (lang_is_ru()) {
        pos = out_append(pos, "  (ключевых слов: ");
        pos = out_int(pos, count);
        pos = out_append(pos, ")");
    } else {
        pos = out_append(pos, "  (");
        pos = out_int(pos, count);
        pos = out_append(pos, " keywords)");
    }
    pos = out_nl(pos);
    for (int i = 0; i < count; ++i) {
        elz_keyword_info k;
        if (elz_script_keyword_info(sc, i, &k) != 0) {
            continue;
        }
        pos = out_sys(pos);
        pos = out_append(pos, display_keyword(k.word));
        if (lang_is_ru()) {
            pos = out_append(pos, "  приоритет ");
            pos = out_int(pos, k.rank);
            pos = out_append(pos, ", правил: ");
            pos = out_int(pos, k.nrules);
            if (k.subst != NULL) {
                pos = out_append(pos, ", замена: ");
                pos = out_append(pos, k.subst);
            }
        } else {
            pos = out_append(pos, "  rank ");
            pos = out_int(pos, k.rank);
            pos = out_append(pos, "  ");
            pos = out_int(pos, k.nrules);
            pos = out_append(pos, " rule(s)");
            if (k.subst != NULL) {
                pos = out_append(pos, " -> ");
                pos = out_append(pos, k.subst);
            }
        }
        pos = out_nl(pos);
    }
    return pos;
}

/* --- low-level helpers (not exported to the browser; used by tests/startup) --- */

const char *elz_wasm_version(void)
{
    return elz_version_string();
}

const char *elz_wasm_doctor_script(void)
{
    return elz_core_builtin_doctor_text(NULL);
}

const char *elz_wasm_greeting(void)
{
    elz_session *s = ensure_init();
    return s != NULL ? elz_session_greeting(s) : "";
}

const char *elz_wasm_respond(int len)
{
    elz_session *s = ensure_init();
    if (s == NULL) {
        return "";
    }
    size_t n = len < 0 ? 0 : (size_t)len;
    if (n > ELZ_WASM_INPUT_CAP - 1) {
        n = ELZ_WASM_INPUT_CAP - 1;
    }
    g_input[n] = '\0';
    const char *reply = NULL;
    if (elz_session_respond(s, g_input, &reply) != ELZ_OK || reply == NULL) {
        return "";
    }
    return reply;
}

void elz_wasm_reset(void)
{
    elz_session *s = ensure_init();
    if (s != NULL) {
        elz_session_reset(s);
    }
}

/* --- browser-facing API (exported) --- */

WASM_API(elz_wasm_input_ptr)
char *elz_wasm_input_ptr(void)
{
    return g_input;
}

WASM_API(elz_wasm_input_cap)
int elz_wasm_input_cap(void)
{
    return (int)ELZ_WASM_INPUT_CAP;
}

WASM_API(elz_wasm_script_count)
int elz_wasm_script_count(void)
{
    return ELZ_WASM_NSCRIPTS;
}

WASM_API(elz_wasm_script_name)
const char *elz_wasm_script_name(int id)
{
    return (id >= 0 && id < ELZ_WASM_NSCRIPTS) ? g_names[id] : "";
}

/* The script's 2-letter language code for the page's language toggle; empty
 * string for an out-of-range id. */
WASM_API(elz_wasm_script_lang)
const char *elz_wasm_script_lang(int id)
{
    return (id >= 0 && id < ELZ_WASM_NSCRIPTS) ? g_langs[id] : "";
}

/* Switch the active script, restart its conversation, and return the lines to
 * render (clear + the new script's greeting). */
WASM_API(elz_wasm_select_script)
const char *elz_wasm_select_script(int id)
{
    ensure_init();
    if (id >= 0 && id < ELZ_WASM_NSCRIPTS && g_session[id] != NULL) {
        g_current = id;
        elz_session_reset(g_session[id]);
    }
    elz_session *s = g_session[g_current];
    size_t pos = out_append(0, "clear\n");
    pos = out_line(pos, "sys", script_display_name());
    pos = out_line(pos, "eliza", s != NULL ? elz_session_greeting(s) : "");
    g_out[pos] = '\0';
    return g_out;
}

WASM_API(elz_wasm_startup)
const char *elz_wasm_startup(void)
{
    elz_session *s = ensure_init();
    size_t pos = 0;
    pos = out_line(pos, "sys", elz_version_string());
    pos = out_line(pos, "sys", msg(MSG_TYPE_HELP));
    pos = out_line(pos, "eliza", s != NULL ? elz_session_greeting(s) : "");
    g_out[pos] = '\0';
    return g_out;
}

WASM_API(elz_wasm_submit)
const char *elz_wasm_submit(int len)
{
    elz_session *s = ensure_init();
    if (s == NULL) {
        g_out[0] = '\0';
        return g_out;
    }

    size_t n = len < 0 ? 0 : (size_t)len;
    if (n > ELZ_WASM_INPUT_CAP - 1) {
        n = ELZ_WASM_INPUT_CAP - 1;
    }
    g_input[n] = '\0';

    /* trim surrounding whitespace */
    char *t = g_input;
    while (*t == ' ' || *t == '\t') {
        t++;
    }
    size_t L = strlen(t);
    while (L > 0 && (t[L - 1] == ' ' || t[L - 1] == '\t' || t[L - 1] == '\n' ||
                     t[L - 1] == '\r')) {
        t[--L] = '\0';
    }

    size_t pos = 0;
    if (t[0] == '/') {
        if (cmd_is(t, "help")) {
            pos = out_line(pos, "sys", msg(MSG_HELP));
            pos = out_line(pos, "sys", msg(MSG_HELP2));
        } else if (cmd_is(t, "version")) {
            pos = out_line(pos, "sys", elz_version_string());
        } else if (cmd_is(t, "script")) {
            pos = out_line(pos, "sys", script_display_name());
            pos = out_line(pos, "eliza", elz_session_greeting(s));
        } else if (cmd_is(t, "rules")) {
            pos = out_rules(pos);
        } else if (cmd_is(t, "stats")) {
            pos = out_stats(pos, s);
        } else if (cmd_is(t, "trace")) {
            g_trace = !g_trace;
            pos = out_line(pos, "sys", lang_is_ru()
                ? (g_trace ? "Трассировка: включена" : "Трассировка: выключена")
                : (g_trace ? "trace: on" : "trace: off"));
        } else if (cmd_is(t, "debug")) {
            g_debug = !g_debug;
            pos = out_line(pos, "sys", lang_is_ru()
                ? (g_debug ? "Отладка: включена" : "Отладка: выключена")
                : (g_debug ? "debug: on" : "debug: off"));
        } else if (cmd_is(t, "reset")) {
            elz_session_reset(s);
            pos = out_append(pos, "clear\n");
            pos = out_line(pos, "sys", msg(MSG_RESET));
            pos = out_line(pos, "eliza", elz_session_greeting(s));
        } else if (cmd_is(t, "quit") || cmd_is(t, "exit")) {
            pos = out_line(pos, "sys", msg(MSG_QUIT));
        } else {
            pos = out_line(pos, "err", msg(MSG_UNKNOWN));
        }
    } else {
        const char *reply = NULL;
        if (elz_session_respond(s, t, &reply) == ELZ_OK && reply != NULL) {
            pos = out_line(pos, "eliza", reply);
            if (g_trace) {
                pos = out_trace(pos, s);
            }
            if (g_debug) {
                pos = out_debug(pos, s);
            }
        }
    }
    g_out[pos] = '\0';
    return g_out;
}

#ifndef __wasm__
/* Native-only teardown so unit tests leave no leaks. */
void elz_wasm_internal_teardown(void)
{
    for (int i = 0; i < ELZ_WASM_NSCRIPTS; ++i) {
        elz_session_destroy(g_session[i]);
        g_session[i] = NULL;
        elz_script_free(g_script[i]);
        g_script[i] = NULL;
    }
    g_inited = 0;
    g_current = 0;
    g_trace = 0;
    g_debug = 0;
}
#endif
