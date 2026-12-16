/* SPDX-License-Identifier: GPL-3.0-or-later */
/* wasm_api.c — WebAssembly binding for the web page. See docs/08-webassembly.md.
 *
 * Drives the real deterministic engine over the embedded DOCTOR script. The
 * script and session are created once (lazily) and live for the page's
 * lifetime. Strings are exchanged in linear memory: the page writes input at
 * elz_wasm_input_ptr(), then calls elz_wasm_respond(len). */
#include <stddef.h>

#include "eliza/eliza.h"

#include "core/embedded.h"
#include "wasm/wasm_api.h"

#ifdef __wasm__
#define WASM_API(name) __attribute__((export_name(#name), visibility("default")))
#else
#define WASM_API(name)
#endif

#define ELZ_WASM_INPUT_CAP ((size_t)1024)

static char g_input[ELZ_WASM_INPUT_CAP];
static elz_script *g_script;
static elz_session *g_session;

static elz_session *ensure_init(void)
{
    if (g_session != NULL) {
        return g_session;
    }
    size_t len = 0;
    const char *text = elz_core_builtin_doctor_text(&len);
    if (elz_script_parse(text, len, &g_script, NULL, 0) != ELZ_OK) {
        return NULL;
    }
    if (elz_session_create(g_script, &g_session) != ELZ_OK) {
        return NULL;
    }
    return g_session;
}

WASM_API(elz_wasm_version)
const char *elz_wasm_version(void)
{
    return elz_version_string();
}

WASM_API(elz_wasm_doctor_script)
const char *elz_wasm_doctor_script(void)
{
    return elz_core_builtin_doctor_text(NULL);
}

WASM_API(elz_wasm_greeting)
const char *elz_wasm_greeting(void)
{
    elz_session *s = ensure_init();
    return s != NULL ? elz_session_greeting(s) : "";
}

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

WASM_API(elz_wasm_reset)
void elz_wasm_reset(void)
{
    elz_session *s = ensure_init();
    if (s != NULL) {
        elz_session_reset(s);
    }
}

WASM_API(elz_wasm_respond)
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

#ifndef __wasm__
/* Native-only teardown so unit tests leave no leaks. */
void elz_wasm_internal_teardown(void)
{
    elz_session_destroy(g_session);
    g_session = NULL;
    elz_script_free(g_script);
    g_script = NULL;
}
#endif
