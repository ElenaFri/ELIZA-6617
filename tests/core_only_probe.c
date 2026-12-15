/* SPDX-License-Identifier: GPL-3.0-or-later */
/* core_only_probe.c — the core/ext separation gate.
 *
 * This program is linked against libeliza_core.a ONLY (see the Makefile
 * `core-only` target). If it fails to link because of an undefined `ext`
 * symbol, then `core` has gained a forbidden dependency on `ext` and the
 * historical/extended separation (docs/03-architecture.md §1) has been broken.
 */
#include <stdio.h>

#include "eliza/eliza.h"

#include "core/arena.h"
#include "core/embedded.h"

int main(void)
{
    elz_arena *a = elz_arena_create(0);
    if (a == NULL) {
        return 1;
    }
    (void)elz_arena_alloc(a, 32);
    elz_arena_destroy(a);

    size_t len = 0;
    (void)elz_core_builtin_doctor_text(&len);

    printf("core-only probe: %s, embedded script = %zu bytes\n",
           elz_version_string(), len);
    return 0;
}
