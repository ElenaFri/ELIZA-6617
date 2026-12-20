/* SPDX-License-Identifier: GPL-3.0-or-later */
/* fuzz_parser.c — libFuzzer driver for the script parser (F-SCR, N-03).
 *
 * Feeds arbitrary bytes to elz_script_parse(). A malformed script must fail
 * cleanly (ELZ_ERR_PARSE, no crash/hang/leak); a well-formed one must yield a
 * script that can create a session, answer a turn, and tear down without a
 * sanitizer finding. Build and run with:
 *     make fuzz
 *     build/bin/fuzz_parser -max_total_time=30 tests/fuzz/corpus-parser
 * See docs/05-testing.md §4. */
#include <stddef.h>
#include <stdint.h>

#include "eliza/eliza.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    elz_script *script = NULL;
    char err[128];
    if (elz_script_parse((const char *)data, size, &script, err, sizeof(err)) == ELZ_OK) {
        elz_session *session = NULL;
        if (elz_session_create(script, &session) == ELZ_OK) {
            const char *reply = NULL;
            elz_session_respond(session, "hello", &reply);
            elz_session_destroy(session);
        }
    }
    elz_script_free(script); /* NULL-safe */
    return 0;
}
