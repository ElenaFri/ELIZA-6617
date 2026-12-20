/* SPDX-License-Identifier: GPL-3.0-or-later */
/* fuzz_respond.c — libFuzzer driver for elz_session_respond (N-03).
 *
 * Drives arbitrary user input through a persistent session over the embedded
 * DOCTOR script. The engine must never crash, hang, or leak, whatever the
 * bytes (control characters, invalid UTF-8, huge lines, punctuation). Build:
 *     make fuzz
 *     build/bin/fuzz_respond -max_total_time=30 tests/fuzz/corpus-respond
 * See docs/05-testing.md §4. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "eliza/eliza.h"
#include "core/embedded.h"

static elz_session *g_session;

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc;
    (void)argv;
    size_t len = 0;
    const char *text = elz_core_builtin_doctor_text(&len);
    elz_script *script = NULL;
    if (elz_script_parse(text, len, &script, NULL, 0) != ELZ_OK) {
        abort();
    }
    if (elz_session_create(script, &g_session) != ELZ_OK) {
        abort();
    }
    return 0; /* the script is intentionally leaked for the process lifetime */
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    /* respond() takes a NUL-terminated C string; the fuzzer buffer is not. */
    char *line = (char *)malloc(size + 1);
    if (line == NULL) {
        return 0;
    }
    memcpy(line, data, size);
    line[size] = '\0';

    const char *reply = NULL;
    elz_session_respond(g_session, line, &reply);

    free(line);
    return 0;
}
