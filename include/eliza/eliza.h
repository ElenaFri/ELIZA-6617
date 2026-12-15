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

/* ------------------------------------------------------------------------- *
 * Engine API (Milestone 2). A parsed script is immutable and may back many
 * sessions; all mutable conversation state lives in the session. The engine is
 * deterministic: identical input sequences yield identical replies.
 * ------------------------------------------------------------------------- */

typedef struct elz_script elz_script;   /* parsed, immutable script  */
typedef struct elz_session elz_session; /* one conversation's state  */

/* Parse a script from memory. On ELZ_ERR_PARSE, `err` (if non-NULL) receives a
 * "line:col: message". Caller owns *out on success. */
elz_status elz_script_parse(const char *text, size_t len, elz_script **out,
                            char *err, size_t errlen);
void elz_script_free(elz_script *script);

/* Create/destroy a conversation over a script. The script must outlive the
 * session. */
elz_status elz_session_create(const elz_script *script, elz_session **out);
void elz_session_destroy(elz_session *session);

/* The opening line to show on session start / after reset (session-owned). */
const char *elz_session_greeting(const elz_session *session);

/* Compute the reply to one line of input. *reply points to a session-owned
 * buffer valid until the next call on this session. Deterministic. */
elz_status elz_session_respond(elz_session *session, const char *input,
                               const char **reply);

/* Clear conversation state (round-robin cursors, memory queue). */
void elz_session_reset(elz_session *session);

#endif /* ELIZA_H */
