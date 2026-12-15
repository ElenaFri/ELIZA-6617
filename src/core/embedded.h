/* SPDX-License-Identifier: GPL-3.0-or-later */
/* embedded.h — access to the compiled-in DOCTOR script.
 *
 * scripts/doctor.eliza is turned into a C byte array at build time by
 * tools/bin2c (output: build/gen/scripts_embedded.c) so the program is
 * self-contained and the fidelity tests need no filesystem.
 * See docs/02-script-format.md §10 and docs/03-architecture.md §2.
 */
#ifndef ELZ_CORE_EMBEDDED_H
#define ELZ_CORE_EMBEDDED_H

#include <stddef.h>

/* Returns the embedded DOCTOR script text (NUL-terminated). If `len_out` is
 * non-NULL it receives the content length in bytes (excluding the terminator). */
const char *elz_core_builtin_doctor_text(size_t *len_out);

#endif /* ELZ_CORE_EMBEDDED_H */
