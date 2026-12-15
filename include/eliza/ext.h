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

/* Returns a static string describing the compiled-in extended features. */
const char *elz_ext_build_info(void);

#endif /* ELIZA_EXT_H */
