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

/* The closing line to show when the user quits, or NULL if the script defines
 * none (the caller should then fall back to its own default). Session-owned. */
const char *elz_session_farewell(const elz_session *session);

/* The script's language code from its optional (LANG ...) line, upper-cased like
 * all script atoms (e.g. "FR"), or NULL if unset. Lets a localised front-end
 * match the chrome to the script's language (compare case-insensitively); the
 * engine itself stays language-neutral. Session-owned. */
const char *elz_session_lang(const elz_session *session);

/* Compute the reply to one line of input. *reply points to a session-owned
 * buffer valid until the next call on this session. Deterministic. */
elz_status elz_session_respond(elz_session *session, const char *input,
                               const char **reply);

/* Clear conversation state (round-robin cursors, memory queue, counters). */
void elz_session_reset(elz_session *session);

/* ------------------------------------------------------------------------- *
 * Introspection (Milestone 5 — observability only). None of these change the
 * replies the engine produces; they expose what the last turn did, the parsed
 * script, and running counters, backing the /trace /debug /rules /stats
 * commands. All are NULL-safe and freestanding (no stdio), so the WebAssembly
 * build can use them too.
 * ------------------------------------------------------------------------- */

/* How the most recent reply was produced. */
typedef enum {
    ELZ_PATH_NONE = 0, /* NONE fallback (or empty reply)      */
    ELZ_PATH_MEMORY,   /* a stored memory was recalled        */
    ELZ_PATH_RULE      /* a keyword rule produced the reply   */
} elz_reply_path;

/* A snapshot of the last turn's decision. `keyword` points into the script
 * (valid for the script's lifetime); the struct is valid until the next call on
 * the session. */
typedef struct {
    elz_reply_path path;
    const char *keyword; /* firing keyword (ELZ_PATH_RULE), else NULL */
    int rank;            /* its rank (ELZ_PATH_RULE), else 0          */
    int decomp;          /* 0-based decomposition index, or -1        */
    int reasm;           /* 0-based reassembly index, or -1           */
    int nwords;          /* tokens scanned from the input             */
    int nkeys;           /* keywords found on the keystack            */
} elz_trace;

/* The last turn's decision trace. NULL-safe (returns NULL). */
const elz_trace *elz_session_trace(const elz_session *session);

/* Number of inputs answered so far (cleared by elz_session_reset). */
unsigned long elz_session_turns(const elz_session *session);

/* Memory queue depth (stored recalls waiting to surface). */
int elz_session_memory_count(const elz_session *session);

/* The last input's normalized tokens, space-joined. Session-owned, valid until
 * the next call; never NULL (may be ""). */
const char *elz_session_last_tokens(const elz_session *session);

/* The last input's ranked keystack: fills up to `max` entries of `words` and/or
 * `ranks` (either may be NULL) and returns the total number of keywords. */
int elz_session_keystack(const elz_session *session, const char **words, int *ranks,
                         int max);

/* The script backing a session (for introspection). NULL-safe. */
const elz_script *elz_session_script(const elz_session *session);

/* Script keyword introspection (keywords are reported in script order). */
typedef struct {
    const char *word;
    const char *subst; /* substitution target, or NULL  */
    int rank;
    int nrules;        /* number of decomposition rules  */
} elz_keyword_info;

int elz_script_keyword_count(const elz_script *script);
/* Fills *out for keyword `index`. Returns 0 on success, -1 if out of range. */
int elz_script_keyword_info(const elz_script *script, int index, elz_keyword_info *out);

#endif /* ELIZA_H */
