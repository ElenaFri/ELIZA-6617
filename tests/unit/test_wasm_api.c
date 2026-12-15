/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_wasm_api.c — native validation of the WebAssembly binding logic.
 *
 * The export attributes are wasm-only (#ifdef __wasm__), so the same C compiles
 * and runs natively, letting us test the JS<->WASM marshaling contract here. */
#include "harness.h"

#include "wasm/wasm_api.h"

#include <string.h>

int main(void)
{
    CHECK(strstr(elz_wasm_version(), "ELIZA 6617") != NULL);
    CHECK(strstr(elz_wasm_doctor_script(), "HOW DO YOU DO") != NULL);
    CHECK(strstr(elz_wasm_greeting(), "YOUR PROBLEM") != NULL);

    char *buf = elz_wasm_input_ptr();
    int cap = elz_wasm_input_cap();
    CHECK(buf != NULL);
    CHECK(cap > 0);

    /* Write input the way the page does, then respond. */
    const char *msg = "i am sad";
    memcpy(buf, msg, strlen(msg));
    const char *reply = elz_wasm_respond((int)strlen(msg));

    CHECK(reply != NULL);
    /* Placeholder responder echoes the input upper-cased. */
    CHECK(strstr(reply, "I AM SAD") != NULL);
    CHECK(strstr(reply, "Milestone 2") != NULL);

    /* Overlong / negative lengths are clamped, never overflow. */
    CHECK(elz_wasm_respond(-5) != NULL);
    CHECK(elz_wasm_respond(1 << 20) != NULL);

    TEST_REPORT("wasm_api");
    return TEST_RESULT();
}
