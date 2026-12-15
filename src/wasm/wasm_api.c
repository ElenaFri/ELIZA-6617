/* SPDX-License-Identifier: GPL-3.0-or-later */
/* wasm_api.c — WebAssembly binding for the web page. See docs/08-webassembly.md.
 *
 * Milestone 1: exposes version, the embedded script, a placeholder greeting,
 * and a placeholder responder that echoes the (upper-cased) input. This fully
 * exercises the JS<->WASM round trip. In Milestone 2 the body of
 * elz_wasm_respond() is swapped for the real engine with no change to the page.
 */
#include <stddef.h>

#include "eliza/version.h"

#include "core/embedded.h"
#include "wasm/wasm_api.h"

#ifdef __wasm__
#define WASM_API(name) __attribute__((export_name(#name), visibility("default")))
#else
#define WASM_API(name)
#endif

#define ELZ_WASM_INPUT_CAP ((size_t)1024)
#define ELZ_WASM_OUTPUT_CAP ((size_t)2048)

static char elz_wasm_input[ELZ_WASM_INPUT_CAP];
static char elz_wasm_output[ELZ_WASM_OUTPUT_CAP];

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
    /* Placeholder: in Milestone 2 the greeting comes from the parsed script. */
    return "HOW DO YOU DO.  PLEASE TELL ME YOUR PROBLEM";
}

WASM_API(elz_wasm_input_ptr)
char *elz_wasm_input_ptr(void)
{
    return elz_wasm_input;
}

WASM_API(elz_wasm_input_cap)
int elz_wasm_input_cap(void)
{
    return (int)ELZ_WASM_INPUT_CAP;
}

static size_t append(size_t o, const char *s)
{
    while (*s != '\0' && o < ELZ_WASM_OUTPUT_CAP - 1) {
        elz_wasm_output[o++] = *s++;
    }
    return o;
}

WASM_API(elz_wasm_respond)
const char *elz_wasm_respond(int len)
{
    size_t n;
    size_t o = 0;

    if (len < 0) {
        len = 0;
    }
    n = (size_t)len;
    if (n > ELZ_WASM_INPUT_CAP - 1) {
        n = ELZ_WASM_INPUT_CAP - 1;
    }

    o = append(o, "YOU SAID: ");
    for (size_t i = 0; i < n && o < ELZ_WASM_OUTPUT_CAP - 1; ++i) {
        char c = elz_wasm_input[i];
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }
        elz_wasm_output[o++] = c;
    }
    o = append(o, "   (the conversational engine arrives in Milestone 2)");
    elz_wasm_output[o] = '\0';
    return elz_wasm_output;
}
