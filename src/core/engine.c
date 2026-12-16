/* SPDX-License-Identifier: GPL-3.0-or-later */
/* engine.c — the ELIZA conversational engine: input scan + keystack,
 * decomposition matching, reassembly with control constructs, and the memory
 * mechanism. Deterministic. See docs/01-eliza-engine.md.
 *
 * Faithful to the 1966 CACM DOCTOR behaviour, verified against the published
 * reference conversation (tests/unit/test_engine.c). A few selection details
 * marked [FIDELITY] are tuned to reproduce that transcript and are the items to
 * confirm against the MAD-SLIP source in Milestone 3 (docs/01 §6). */
#include "eliza/eliza.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "core/alloc.h"
#include "core/cstr.h"
#include "core/script.h"

#define ELZ_MAX_WORDS 96
#define ELZ_MAX_COMP 16
#define ELZ_MEM_CAP 24
#define ELZ_MEM_LEN 256
#define ELZ_REPLY_LEN 2048
#define ELZ_TOK_STORE 2048
#define ELZ_REDIRECT_DEPTH 16

struct elz_session {
    const elz_script *s;
    uint16_t cursor[ELZ_MAX_RULES];
    char mem[ELZ_MEM_CAP][ELZ_MEM_LEN];
    int mem_head;
    int mem_count;
    char reply[ELZ_REPLY_LEN];
};

typedef struct {
    int start;
    int end;
} span;

/* ------------------------------------------------------------------ session */

static void session_reset_state(elz_session *se)
{
    for (int i = 0; i < ELZ_MAX_RULES; ++i) {
        se->cursor[i] = 0;
    }
    /* [FIDELITY] The first stored memory uses the last memory transform in the
     * CACM reference transcript, so the memory cursor starts at nmem-1. */
    if (se->s->nmem > 0) {
        se->cursor[se->s->mem_cursor_id] = (uint16_t)(se->s->nmem - 1);
    }
    se->mem_head = 0;
    se->mem_count = 0;
}

elz_status elz_session_create(const elz_script *script, elz_session **out)
{
    if (script == NULL || out == NULL) {
        return ELZ_ERR_INVALID;
    }
    elz_session *se = ELZ_MALLOC(sizeof(*se));
    if (se == NULL) {
        return ELZ_ERR_NOMEM;
    }
    se->s = script;
    session_reset_state(se);
    *out = se;
    return ELZ_OK;
}

void elz_session_destroy(elz_session *session)
{
    free(session);
}

void elz_session_reset(elz_session *session)
{
    if (session != NULL) {
        session_reset_state(session);
    }
}

const char *elz_session_greeting(const elz_session *session)
{
    return session != NULL ? session->s->greeting : "";
}

/* -------------------------------------------------------------------- scan */

static bool is_delim_char(char c)
{
    return c == ',' || c == '.' || c == '!' || c == '?';
}

/* Tokenise and normalise input, applying substitutions and building the
 * keystack for the active phrase. Delimiters are ',', '.', '!', '?' and the
 * word "BUT": on a delimiter, stop if a keyword was found, else drop the words
 * scanned so far and continue. [FIDELITY] "BUT" as a delimiter is required by
 * the CACM transcript. */
static void scan(const elz_script *s, const char *in, char *store, char **words,
                 int *nwords, const elz_keyword **keys, int *nkeys)
{
    int nw = 0;
    int nk = 0;
    size_t sp = 0;
    size_t i = 0;

    while (in[i] != '\0') {
        char c = in[i];
        if (elz_is_space(c)) {
            i++;
            continue;
        }
        if (is_delim_char(c)) {
            if (nk > 0) {
                break;
            }
            nw = 0;
            sp = 0;
            i++;
            continue;
        }
        if (!elz_is_word_char(c)) {
            i++;
            continue;
        }

        /* read a word */
        char tok[64];
        size_t tl = 0;
        while (in[i] != '\0' && elz_is_word_char(in[i])) {
            if (tl < sizeof(tok) - 1) {
                tok[tl++] = elz_upper(in[i]);
            }
            i++;
        }
        tok[tl] = '\0';

        if (strcmp(tok, "BUT") == 0) {
            if (nk > 0) {
                break;
            }
            nw = 0;
            sp = 0;
            continue;
        }

        const elz_keyword *de = elz_script_lookup(s, tok);
        const char *working;
        if (de != NULL && de->subst != NULL) {
            working = de->subst; /* script-owned, persists */
        } else if (sp + tl + 1 <= ELZ_TOK_STORE) {
            memcpy(store + sp, tok, tl + 1);
            working = store + sp;
            sp += tl + 1;
        } else {
            working = ""; /* out of scratch space: drop */
        }

        if (nw < ELZ_MAX_WORDS) {
            words[nw++] = (char *)working;
        }
        if (de != NULL && de->is_keyword && nk < ELZ_MAX_WORDS) {
            keys[nk++] = de;
        }
    }

    *nwords = nw;
    *nkeys = nk;
}

/* Stable sort of the keystack by rank descending (ties keep first appearance). */
static void sort_keys(const elz_keyword **keys, int n)
{
    for (int i = 1; i < n; ++i) {
        const elz_keyword *k = keys[i];
        int j = i - 1;
        while (j >= 0 && keys[j]->rank < k->rank) {
            keys[j + 1] = keys[j];
            j--;
        }
        keys[j + 1] = k;
    }
}

/* ---------------------------------------------------------------- matching */

static bool word_in_set(const char *w, const char *const *set, int n)
{
    for (int i = 0; i < n; ++i) {
        if (strcmp(w, set[i]) == 0) {
            return true;
        }
    }
    return false;
}

static bool match(const elz_script *s, const elz_decomp_elem *d, int nd, int pi,
                  char *const *words, int nw, int wi, span *comp)
{
    if (pi == nd) {
        return wi == nw;
    }
    const elz_decomp_elem *e = &d[pi];
    switch (e->kind) {
    case ELZ_D_WILD:
        for (int k = 0; wi + k <= nw; ++k) {
            comp[pi].start = wi;
            comp[pi].end = wi + k;
            if (match(s, d, nd, pi + 1, words, nw, wi + k, comp)) {
                return true;
            }
        }
        return false;
    case ELZ_D_COUNT:
        if (wi + e->count > nw) {
            return false;
        }
        comp[pi].start = wi;
        comp[pi].end = wi + e->count;
        return match(s, d, nd, pi + 1, words, nw, wi + e->count, comp);
    case ELZ_D_LIT:
        if (wi < nw && strcmp(words[wi], e->lit) == 0) {
            comp[pi].start = wi;
            comp[pi].end = wi + 1;
            return match(s, d, nd, pi + 1, words, nw, wi + 1, comp);
        }
        return false;
    case ELZ_D_SET:
        if (wi < nw && word_in_set(words[wi], e->set, e->set_n)) {
            comp[pi].start = wi;
            comp[pi].end = wi + 1;
            return match(s, d, nd, pi + 1, words, nw, wi + 1, comp);
        }
        return false;
    case ELZ_D_TAG:
        if (wi < nw) {
            const elz_keyword *de = elz_script_lookup(s, words[wi]);
            if (de != NULL && (de->tags & e->tags) != 0) {
                comp[pi].start = wi;
                comp[pi].end = wi + 1;
                return match(s, d, nd, pi + 1, words, nw, wi + 1, comp);
            }
        }
        return false;
    }
    return false;
}

/* ------------------------------------------------------------- build reply */

static size_t emit_word(char *out, size_t pos, bool *first, const char *w)
{
    if (!*first && pos < ELZ_REPLY_LEN - 1) {
        out[pos++] = ' ';
    }
    *first = false;
    for (const char *p = w; *p != '\0' && pos < ELZ_REPLY_LEN - 1; ++p) {
        out[pos++] = *p;
    }
    return pos;
}

static void build_reply(char *out, const elz_rpart *parts, int nparts,
                        char *const *words, const span *comp, int ncomp)
{
    size_t pos = 0;
    bool first = true;
    for (int i = 0; i < nparts; ++i) {
        if (parts[i].lit != NULL) {
            pos = emit_word(out, pos, &first, parts[i].lit);
        } else {
            int ci = parts[i].ref - 1;
            if (ci >= 0 && ci < ncomp) {
                for (int w = comp[ci].start; w < comp[ci].end; ++w) {
                    pos = emit_word(out, pos, &first, words[w]);
                }
            }
        }
    }
    out[pos] = '\0';
}

/* Build a word list from a PRE template (for reprocessing). */
static int build_words(const elz_rpart *parts, int nparts, char *const *words,
                       const span *comp, int ncomp, char **out, int cap)
{
    int n = 0;
    for (int i = 0; i < nparts && n < cap; ++i) {
        if (parts[i].lit != NULL) {
            out[n++] = (char *)parts[i].lit;
        } else {
            int ci = parts[i].ref - 1;
            if (ci >= 0 && ci < ncomp) {
                for (int w = comp[ci].start; w < comp[ci].end && n < cap; ++w) {
                    out[n++] = words[w];
                }
            }
        }
    }
    return n;
}

/* --------------------------------------------------------------- transform */

/* Returns true and fills se->reply on success; false means "no response from
 * this keyword" (try the next keyword on the stack). */
static bool transform(elz_session *se, const elz_keyword *kw, char **words, int nwords)
{
    char *prebuf[ELZ_MAX_WORDS];

    for (int depth = 0; depth < ELZ_REDIRECT_DEPTH && kw != NULL; ++depth) {
        bool redirected = false;
        /* Check !redirected first: a redirect may set kw to NULL (target keyword
         * absent), and && evaluates left-to-right, so testing kw->nrules first
         * would dereference that NULL on the next iteration. */
        for (int ri = 0; !redirected && ri < kw->nrules; ++ri) {
            const elz_rule *rule = &kw->rules[ri];
            span comp[ELZ_MAX_COMP];
            if (rule->ndecomp > ELZ_MAX_COMP) {
                continue;
            }
            if (!match(se->s, rule->decomp, rule->ndecomp, 0, words, nwords, 0, comp)) {
                continue;
            }
            int idx = se->cursor[rule->rule_id];
            if (rule->nreasm > 0) {
                se->cursor[rule->rule_id] =
                    (uint16_t)((idx + 1) % rule->nreasm);
            }
            const elz_reasm *re = &rule->reasm[idx];
            switch (re->kind) {
            case ELZ_R_NORMAL:
                build_reply(se->reply, re->parts, re->nparts, words, comp, rule->ndecomp);
                return true;
            case ELZ_R_NEWKEY:
                return false;
            case ELZ_R_REF:
                kw = elz_script_lookup(se->s, re->redirect);
                redirected = true;
                break;
            case ELZ_R_PRE: {
                int n = build_words(re->parts, re->nparts, words, comp, rule->ndecomp,
                                    prebuf, ELZ_MAX_WORDS);
                for (int i = 0; i < n; ++i) {
                    words[i] = prebuf[i];
                }
                nwords = n;
                kw = elz_script_lookup(se->s, re->redirect);
                redirected = true;
                break;
            }
            }
        }
        if (!redirected) {
            return false; /* no decomposition matched */
        }
    }
    return false;
}

/* ---------------------------------------------------------------- memory */

static void memory_push(elz_session *se, char **words, int nwords)
{
    const elz_script *s = se->s;
    int idx = se->cursor[s->mem_cursor_id];
    se->cursor[s->mem_cursor_id] = (uint16_t)((idx + 1) % s->nmem);

    const elz_memrule *m = &s->mem[idx];
    span comp[ELZ_MAX_COMP];
    if (m->ndecomp > ELZ_MAX_COMP) {
        return;
    }
    if (!match(s, m->decomp, m->ndecomp, 0, words, nwords, 0, comp)) {
        return;
    }
    char buf[ELZ_REPLY_LEN];
    build_reply(buf, m->parts, m->nparts, words, comp, m->ndecomp);

    int slot = (se->mem_head + se->mem_count) % ELZ_MEM_CAP;
    if (se->mem_count == ELZ_MEM_CAP) {
        se->mem_head = (se->mem_head + 1) % ELZ_MEM_CAP; /* evict oldest */
    } else {
        se->mem_count++;
    }
    size_t n = 0;
    for (; buf[n] != '\0' && n < ELZ_MEM_LEN - 1; ++n) {
        se->mem[slot][n] = buf[n];
    }
    se->mem[slot][n] = '\0';
}

static bool memory_pop(elz_session *se)
{
    if (se->mem_count == 0) {
        return false;
    }
    const char *src = se->mem[se->mem_head];
    se->mem_head = (se->mem_head + 1) % ELZ_MEM_CAP;
    se->mem_count--;
    size_t n = 0;
    for (; src[n] != '\0' && n < ELZ_REPLY_LEN - 1; ++n) {
        se->reply[n] = src[n];
    }
    se->reply[n] = '\0';
    return true;
}

static void none_reply(elz_session *se)
{
    const elz_keyword *none = se->s->none;
    if (none == NULL || none->nrules == 0) {
        se->reply[0] = '\0';
        return;
    }
    const elz_rule *rule = &none->rules[0];
    int idx = se->cursor[rule->rule_id];
    if (rule->nreasm > 0) {
        se->cursor[rule->rule_id] = (uint16_t)((idx + 1) % rule->nreasm);
    }
    const elz_reasm *re = &rule->reasm[idx];
    span comp[1] = {{0, 0}};
    build_reply(se->reply, re->parts, re->nparts, NULL, comp, 0);
}

/* ---------------------------------------------------------------- respond */

elz_status elz_session_respond(elz_session *se, const char *input, const char **reply)
{
    if (se == NULL || input == NULL || reply == NULL) {
        return ELZ_ERR_INVALID;
    }

    char store[ELZ_TOK_STORE];
    char *words[ELZ_MAX_WORDS];
    const elz_keyword *keys[ELZ_MAX_WORDS];
    int nwords = 0;
    int nkeys = 0;

    scan(se->s, input, store, words, &nwords, keys, &nkeys);

    if (nkeys == 0) {
        if (!memory_pop(se)) {
            none_reply(se);
        }
        *reply = se->reply;
        return ELZ_OK;
    }

    sort_keys(keys, nkeys);

    if (se->s->mem_keyword != NULL && se->s->nmem > 0 &&
        strcmp(keys[0]->word, se->s->mem_keyword) == 0) {
        memory_push(se, words, nwords);
    }

    for (int i = 0; i < nkeys; ++i) {
        if (transform(se, keys[i], words, nwords)) {
            *reply = se->reply;
            return ELZ_OK;
        }
    }

    none_reply(se);
    *reply = se->reply;
    return ELZ_OK;
}
