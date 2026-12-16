/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ext.h — ELIZA 6617 extended-features module (public surface).
 *
 * The extended module (modern, opt-in features) is built as a separate static
 * library, libeliza_ext.a, and may depend on `core` but never the reverse.
 * See docs/03-architecture.md §1. Milestone 1 ships only a build-info stub;
 * the real extensions arrive in Milestone 5.
 */
#ifndef ELIZA_EXT_H
#define ELIZA_EXT_H

#include <stddef.h>

#include "eliza/eliza.h"

/* Returns a static string describing the compiled-in extended features. */
const char *elz_ext_build_info(void);

/* Load and parse a script from a file on disk (an extension over the built-in
 * DOCTOR script). On ELZ_ERR_IO / ELZ_ERR_PARSE, `err` (if non-NULL) receives a
 * human-readable message. Caller owns *out on success. */
elz_status elz_ext_load_script_file(const char *path, elz_script **out, char *err,
                                    size_t errlen);

#endif /* ELIZA_EXT_H */
