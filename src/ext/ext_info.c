/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ext_info.c — placeholder for the extended-features module.
 *
 * Exists so libeliza_ext.a is built from Milestone 1 onward and the core/ext
 * separation gate (`make core-only`) is meaningful. Real extensions land in
 * Milestone 5. See docs/03-architecture.md §1 and docs/07-roadmap.md.
 */
#include "eliza/ext.h"

const char *elz_ext_build_info(void)
{
    return "extended features: none yet (Milestone 5)";
}
