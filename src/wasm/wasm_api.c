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
#define ELZ_WASM_OUT_CAP ((size_t)4096)
#define ELZ_WASM_NSCRIPTS 2

/* The enriched script, embedded by the build (scripts_extended_embedded.c). */
extern const unsigned char elz_wasm_extended_script[];
extern const size_t elz_wasm_extended_script_len;

static const char *const g_names[ELZ_WASM_NSCRIPTS] = {
    "DOCTOR (1966)",
    "Extended vocabulary",
};

static char g_input[ELZ_WASM_INPUT_CAP];
static char g_out[ELZ_WASM_OUT_CAP];
static elz_script *g_script[ELZ_WASM_NSCRIPTS];
static elz_session *g_session[ELZ_WASM_NSCRIPTS];
static int g_current;
static int g_inited;

static void script_text(int id, const char **text, size_t *len)
{
    if (id == 1) {
        *text = (const char *)elz_wasm_extended_script;
        *len = elz_wasm_extended_script_len;
    } else {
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
    pos = out_line(pos, "sys", g_names[g_current]);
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
    pos = out_line(pos, "sys", "Type /help for commands.");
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
            pos = out_line(pos, "sys", "Commands: /help  /version  /script  /reset  /quit");
            pos = out_line(pos, "sys", "Anything else you type is sent to ELIZA.");
        } else if (cmd_is(t, "version")) {
            pos = out_line(pos, "sys", elz_version_string());
        } else if (cmd_is(t, "script")) {
            pos = out_line(pos, "sys", g_names[g_current]);
            pos = out_line(pos, "eliza", elz_session_greeting(s));
        } else if (cmd_is(t, "reset")) {
            elz_session_reset(s);
            pos = out_append(pos, "clear\n");
            pos = out_line(pos, "sys", "(conversation reset)");
            pos = out_line(pos, "eliza", elz_session_greeting(s));
        } else if (cmd_is(t, "quit") || cmd_is(t, "exit")) {
            pos = out_line(pos, "sys",
                           "There's nowhere to go in a browser - just close the tab. :)");
        } else {
            pos = out_line(pos, "err", "Unknown command (try /help)");
        }
    } else {
        const char *reply = NULL;
        if (elz_session_respond(s, t, &reply) == ELZ_OK && reply != NULL) {
            pos = out_line(pos, "eliza", reply);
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
}
#endif
