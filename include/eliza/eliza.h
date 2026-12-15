/* SPDX-License-Identifier: GPL-3.0-or-later */
/* eliza.h — ELIZA 6617 public API.
 *
 * Milestone 1 (project foundation) exposes only the stable foundation surface:
 * version information and the shared status enum. The conversational engine API
 * (elz_script / elz_session), specified in docs/03-architecture.md §3, is
 * introduced in Milestone 2.
 */
#ifndef ELIZA_H
#define ELIZA_H

#include <stddef.h>

#include "eliza/version.h"

/* Status codes returned by fallible ELIZA 6617 APIs. */
typedef enum {
    ELZ_OK = 0,      /* success                               */
    ELZ_ERR_IO,      /* I/O failure (e.g. reading a script)   */
    ELZ_ERR_PARSE,   /* malformed script                      */
    ELZ_ERR_NOMEM,   /* allocation failure                    */
    ELZ_ERR_INVALID  /* invalid argument or state             */
} elz_status;

/* Returns a static human-readable string for a status code. */
const char *elz_status_string(elz_status status);

#endif /* ELIZA_H */
