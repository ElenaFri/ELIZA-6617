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
#define ELZ_CONTEXT_LEN 256
#define ELZ_REDIRECT_DEPTH 16

struct elz_session {
    const elz_script *s;
    uint16_t cursor[ELZ_MAX_RULES];
    char mem[ELZ_MEM_CAP][ELZ_MEM_LEN];
    int mem_head;
    int mem_count;
    char reply[ELZ_REPLY_LEN];
    /* --- observability (recorded each turn; never affects the reply) --- */
    unsigned long turns;
    elz_trace trace;
    const elz_keyword *dbg_keys[ELZ_MAX_WORDS];
    int dbg_nkeys;
    char dbg_tokens[ELZ_TOK_STORE];
    char *last_input;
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
    se->turns = 0;
    se->dbg_nkeys = 0;
    se->dbg_tokens[0] = '\0';
    if (se->last_input != NULL) {
        se->last_input[0] = '\0';
    }
    se->trace = (elz_trace){.path = ELZ_PATH_NONE, .decomp = -1, .reasm = -1};
}

elz_status elz_session_create(const elz_script *script, elz_session **out)
{
    if (script == NULL || out == NULL) {
        return ELZ_ERR_INVALID;
    }
    *out = NULL;
    elz_session *se = ELZ_MALLOC(sizeof(*se));
    if (se == NULL) {
        return ELZ_ERR_NOMEM;
    }
    se->s = script;
    se->last_input = NULL;
    if (script->has_context) {
        se->last_input = ELZ_MALLOC(ELZ_CONTEXT_LEN);
        if (se->last_input == NULL) {
            free(se);
            return ELZ_ERR_NOMEM;
        }
    }
    session_reset_state(se);
    *out = se;
    return ELZ_OK;
}

void elz_session_destroy(elz_session *session)
{
    if (session != NULL) {
        free(session->last_input);
        free(session);
    }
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

const char *elz_session_farewell(const elz_session *session)
{
    return session != NULL ? session->s->farewell : NULL;
}

const char *elz_session_lang(const elz_session *session)
{
    return session != NULL ? session->s->lang : NULL;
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
static void scan(const elz_script *s, const char *in, char *store, const char **words,
                 int *nwords, const elz_keyword **keys, int *nkeys,
                 char *context, size_t context_cap)
{
    int nw = 0;
    int nk = 0;
    size_t sp = 0;
    size_t context_len = 0;
    bool context_full = false;
    size_t i = 0;
    if (context != NULL) {
        context[0] = '\0';
    }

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
            context_len = 0;
            context_full = false;
            if (context != NULL) {
                context[0] = '\0';
            }
            i++;
            continue;
        }
        if (!elz_is_word_char(c)) {
            i++;
            continue;
        }

        /* read a word (raw bytes), then upper-case/UTF-8-fold the whole token */
        char tok[64];
        size_t tl = 0;
        while (in[i] != '\0' && elz_is_word_char(in[i])) {
            if (tl < sizeof(tok) - 1) {
                tok[tl++] = in[i];
            }
            i++;
        }
        tok[tl] = '\0';
        elz_fold(tok, tl);
        bool token_truncated = in[i] != '\0' && elz_is_word_char(in[i]);

        if (strcmp(tok, "BUT") == 0) {
            if (nk > 0) {
                break;
            }
            nw = 0;
            sp = 0;
            context_len = 0;
            context_full = false;
            if (context != NULL) {
                context[0] = '\0';
            }
            continue;
        }

        if (context != NULL && token_truncated) {
            context_full = true;
        } else if (context != NULL && !context_full) {
            size_t need = tl + (context_len > 0 ? 1u : 0u);
            if (need <= context_cap - 1 - context_len) {
                if (context_len > 0) {
                    context[context_len++] = ' ';
                }
                memcpy(context + context_len, tok, tl);
                context_len += tl;
                context[context_len] = '\0';
            } else {
                context_full = true;
            }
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
            words[nw++] = working;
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
                  const char *const *words, int nw, int wi, span *comp)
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

static size_t emit_quoted(char *out, size_t pos, bool *first, const char *text)
{
    if (!*first && pos < ELZ_REPLY_LEN - 1) {
        out[pos++] = ' ';
    }
    *first = false;
    if (pos < ELZ_REPLY_LEN - 1) {
        out[pos++] = '\"';
    }
    for (const char *p = text; *p != '\0' && pos < ELZ_REPLY_LEN - 1; ++p) {
        out[pos++] = *p;
    }
    if (pos < ELZ_REPLY_LEN - 1) {
        out[pos++] = '\"';
    }
    return pos;
}

static void build_reply(char *out, const elz_rpart *parts, int nparts,
                        const char *const *words, const span *comp, int ncomp,
                        const char *last_input, bool *used_last)
{
    size_t pos = 0;
    bool first = true;
    for (int i = 0; i < nparts; ++i) {
        if (parts[i].last_input) {
            if (last_input != NULL && last_input[0] != '\0') {
                pos = emit_quoted(out, pos, &first, last_input);
                if (used_last != NULL) {
                    *used_last = true;
                }
            }
        } else if (parts[i].lit != NULL) {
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
static int build_words(const elz_rpart *parts, int nparts, const char *const *words,
                       const span *comp, int ncomp, const char **out, int cap)
{
    int n = 0;
    for (int i = 0; i < nparts && n < cap; ++i) {
        if (parts[i].lit != NULL) {
            out[n++] = parts[i].lit;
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

static bool reasm_uses_last(const elz_reasm *re)
{
    for (int i = 0; i < re->nparts; ++i) {
        if (re->parts[i].last_input) {
            return true;
        }
    }
    return false;
}

static bool select_reasm(const elz_rule *rule, int start, bool has_context, int *out)
{
    for (int offset = 0; offset < rule->nreasm; ++offset) {
        int idx = (start + offset) % rule->nreasm;
        if (has_context || !reasm_uses_last(&rule->reasm[idx])) {
            *out = idx;
            return true;
        }
    }
    return false;
}

/* Returns true and fills se->reply on success; false means "no response from
 * this keyword" (try the next keyword on the stack). */
static bool transform(elz_session *se, const elz_keyword *kw, const char **words,
                      int nwords, bool *used_last)
{
    const char *prebuf[ELZ_MAX_WORDS];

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
            for (int ri2 = 0; ri2 < rule->nreasm; ++ri2) {
                if (reasm_uses_last(&rule->reasm[ri2])) {
                    *used_last = true;
                    break;
                }
            }
            int idx;
            if (rule->nreasm == 0 ||
                !select_reasm(rule, se->cursor[rule->rule_id],
                              se->last_input != NULL && se->last_input[0] != '\0', &idx)) {
                continue;
            }
            se->cursor[rule->rule_id] =
                (uint16_t)((idx + 1) % rule->nreasm);
            const elz_reasm *re = &rule->reasm[idx];
            switch (re->kind) {
            case ELZ_R_NORMAL:
                build_reply(se->reply, re->parts, re->nparts, words, comp, rule->ndecomp,
                            se->last_input, used_last);
                se->trace.path = ELZ_PATH_RULE;
                se->trace.keyword = kw->word;
                se->trace.rank = kw->rank;
                se->trace.decomp = ri;
                se->trace.reasm = idx;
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

static void memory_push(elz_session *se, const char **words, int nwords)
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
    build_reply(buf, m->parts, m->nparts, words, comp, m->ndecomp, NULL, NULL);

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

static void none_reply(elz_session *se, bool *used_last)
{
    const elz_keyword *none = se->s->none;
    if (none == NULL || none->nrules == 0) {
        se->reply[0] = '\0';
        return;
    }
    const elz_rule *rule = &none->rules[0];
    int idx;
    if (!select_reasm(rule, se->cursor[rule->rule_id],
                      se->last_input != NULL && se->last_input[0] != '\0', &idx)) {
        se->reply[0] = '\0';
        return;
    }
    se->cursor[rule->rule_id] = (uint16_t)((idx + 1) % rule->nreasm);
    const elz_reasm *re = &rule->reasm[idx];
    span comp[1] = {{0, 0}};
    build_reply(se->reply, re->parts, re->nparts, NULL, comp, 0,
                se->last_input, used_last);
}

/* --------------------------------------------------------- observability */

/* Snapshot the normalised tokens as a space-joined display string. */
static void record_tokens(elz_session *se, const char *const *words, int nwords)
{
    size_t pos = 0;
    for (int i = 0; i < nwords; ++i) {
        if (i > 0 && pos < sizeof(se->dbg_tokens) - 1) {
            se->dbg_tokens[pos++] = ' ';
        }
        for (const char *p = words[i]; *p != '\0' && pos < sizeof(se->dbg_tokens) - 1; ++p) {
            se->dbg_tokens[pos++] = *p;
        }
    }
    se->dbg_tokens[pos] = '\0';
}

static void update_context(elz_session *se, const char *current, bool used_last)
{
    if (se->last_input == NULL || current == NULL || used_last) {
        return;
    }
    memcpy(se->last_input, current, strlen(current) + 1);
}

/* ---------------------------------------------------------------- respond */

elz_status elz_session_respond(elz_session *se, const char *input, const char **reply)
{
    if (se == NULL || input == NULL || reply == NULL) {
        return ELZ_ERR_INVALID;
    }

    char store[ELZ_TOK_STORE];
    const char *words[ELZ_MAX_WORDS];
    const elz_keyword *keys[ELZ_MAX_WORDS];
    int nwords = 0;
    int nkeys = 0;

    char current_context[ELZ_CONTEXT_LEN];
    char *context = se->last_input != NULL ? current_context : NULL;
    scan(se->s, input, store, words, &nwords, keys, &nkeys,
         context, context != NULL ? sizeof(current_context) : 0);

    /* Record the turn for introspection; this never affects the reply. */
    se->turns++;
    se->trace = (elz_trace){.path = ELZ_PATH_NONE, .decomp = -1, .reasm = -1,
                            .nwords = nwords, .nkeys = nkeys};
    record_tokens(se, words, nwords);
    se->dbg_nkeys = 0;

    bool used_last = false;
    if (nkeys == 0) {
        if (memory_pop(se)) {
            se->trace.path = ELZ_PATH_MEMORY;
        } else {
            none_reply(se, &used_last);
        }
        update_context(se, context, used_last);
        *reply = se->reply;
        return ELZ_OK;
    }

    sort_keys(keys, nkeys);

    se->dbg_nkeys = nkeys < ELZ_MAX_WORDS ? nkeys : ELZ_MAX_WORDS;
    for (int i = 0; i < se->dbg_nkeys; ++i) {
        se->dbg_keys[i] = keys[i];
    }

    if (se->s->mem_keyword != NULL && se->s->nmem > 0 &&
        strcmp(keys[0]->word, se->s->mem_keyword) == 0) {
        memory_push(se, words, nwords);
    }

    for (int i = 0; i < nkeys; ++i) {
        if (transform(se, keys[i], words, nwords, &used_last)) {
            update_context(se, context, used_last);
            *reply = se->reply;
            return ELZ_OK;
        }
    }

    none_reply(se, &used_last);
    update_context(se, context, used_last);
    *reply = se->reply;
    return ELZ_OK;
}

/* -------------------------------------------------------- introspection */

const elz_trace *elz_session_trace(const elz_session *se)
{
    return se != NULL ? &se->trace : NULL;
}

unsigned long elz_session_turns(const elz_session *se)
{
    return se != NULL ? se->turns : 0;
}

int elz_session_memory_count(const elz_session *se)
{
    return se != NULL ? se->mem_count : 0;
}

const char *elz_session_last_tokens(const elz_session *se)
{
    return se != NULL ? se->dbg_tokens : "";
}

int elz_session_keystack(const elz_session *se, const char **words, int *ranks, int max)
{
    if (se == NULL) {
        return 0;
    }
    int n = se->dbg_nkeys < max ? se->dbg_nkeys : max;
    for (int i = 0; i < n; ++i) {
        if (words != NULL) {
            words[i] = se->dbg_keys[i]->word;
        }
        if (ranks != NULL) {
            ranks[i] = se->dbg_keys[i]->rank;
        }
    }
    return se->dbg_nkeys;
}

const elz_script *elz_session_script(const elz_session *se)
{
    return se != NULL ? se->s : NULL;
}

int elz_script_keyword_count(const elz_script *s)
{
    return s != NULL ? s->nkeys : 0;
}

int elz_script_keyword_info(const elz_script *s, int index, elz_keyword_info *out)
{
    if (s == NULL || out == NULL || index < 0 || index >= s->nkeys) {
        return -1;
    }
    const elz_keyword *kw = &s->keys[index];
    out->word = kw->word;
    out->subst = kw->subst;
    out->rank = kw->rank;
    out->nrules = kw->nrules;
    return 0;
}
