/* SPDX-License-Identifier: GPL-3.0-or-later */
/* parser.c — build the immutable script model from an S-expression tree, and
 * provide dictionary lookup and teardown. See script.h, sexpr.h,
 * docs/02-script-format.md. */
#include "eliza/eliza.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

#include "core/arena.h"
#include "core/cstr.h"
#include "core/script.h"
#include "core/sexpr.h"

typedef struct {
    elz_arena *a;
    elz_script *s;
    int rule_counter;
    bool failed;
    char *err;
    size_t errlen;
} pctx;

static void perr(pctx *c, const char *msg)
{
    if (c->failed) {
        return;
    }
    c->failed = true;
    if (c->err != NULL && c->errlen > 0) {
        size_t i = 0;
        for (; i < c->errlen - 1 && msg[i] != '\0'; ++i) {
            c->err[i] = msg[i];
        }
        c->err[i] = '\0';
    }
}

static bool is_atom(const elz_sx *n)
{
    return n != NULL && !n->is_list;
}

static bool atom_eq(const elz_sx *n, const char *s)
{
    return is_atom(n) && strcmp(n->atom, s) == 0;
}

static bool parse_int(const char *s, int *out)
{
    if (s == NULL || *s == '\0') {
        return false;
    }
    int v = 0;
    for (const char *p = s; *p != '\0'; ++p) {
        if (!elz_is_digit(*p)) {
            return false;
        }
        int digit = *p - '0';
        if (v > (INT_MAX - digit) / 10) {
            v = INT_MAX; /* saturate instead of overflowing (would be UB) */
        } else {
            v = v * 10 + digit;
        }
    }
    *out = v;
    return true;
}

static int count_children(const elz_sx *list)
{
    int n = 0;
    for (const elz_sx *c = list->head; c != NULL; c = c->next) {
        ++n;
    }
    return n;
}

static const char *dup(pctx *c, const char *s)
{
    char *p = elz_arena_strdup(c->a, s);
    if (p == NULL) {
        perr(c, "out of memory");
    }
    return p;
}

static int tag_id(pctx *c, const char *name)
{
    for (int i = 0; i < c->s->ntags; ++i) {
        if (strcmp(c->s->tagnames[i], name) == 0) {
            return i;
        }
    }
    if (c->s->ntags >= ELZ_MAX_TAGS) {
        perr(c, "too many tag classes");
        return 0;
    }
    const char *copy = dup(c, name);
    if (copy == NULL) {
        return 0; /* dup() already flagged the failure; don't store NULL */
    }
    c->s->tagnames[c->s->ntags] = copy;
    return c->s->ntags++;
}

/* --- decomposition --- */

static elz_tagmask tagmask_from_list(pctx *c, const elz_sx *list)
{
    elz_tagmask m = 0;
    for (const elz_sx *a = list->head; a != NULL; a = a->next) {
        if (!is_atom(a)) {
            continue;
        }
        const char *name = a->atom;
        if (name[0] == '/') {
            name++;
        }
        if (name[0] == '\0') {
            continue;
        }
        m |= (elz_tagmask)1u << tag_id(c, name);
    }
    return m;
}

static void set_from_list(pctx *c, const elz_sx *list, const char *const **out,
                          int *out_n)
{
    int n = 0;
    for (const elz_sx *a = list->head; a != NULL; a = a->next) {
        if (is_atom(a)) {
            n++;
        }
    }
    const char **arr = elz_arena_alloc(c->a, (size_t)n * sizeof(*arr));
    if (arr == NULL && n > 0) {
        perr(c, "out of memory");
        *out = NULL;
        *out_n = 0;
        return;
    }
    int k = 0;
    bool first = true;
    for (const elz_sx *a = list->head; a != NULL; a = a->next) {
        if (!is_atom(a)) {
            continue;
        }
        const char *w = a->atom;
        if (first) {
            first = false;
            if (w[0] == '*') {
                w++; /* "(*AM ...)" -> first member is "AM" */
            }
            if (w[0] == '\0') {
                continue; /* lone "*" separator */
            }
        }
        arr[k++] = dup(c, w);
    }
    *out = arr;
    *out_n = k;
}

static void parse_decomp(pctx *c, const elz_sx *list, elz_decomp_elem **out, int *out_n)
{
    int n = count_children(list);
    elz_decomp_elem *elems = elz_arena_alloc(c->a, (size_t)n * sizeof(*elems));
    if (elems == NULL && n > 0) {
        perr(c, "out of memory");
        *out = NULL;
        *out_n = 0;
        return;
    }
    int k = 0;
    for (const elz_sx *ch = list->head; ch != NULL; ch = ch->next) {
        elz_decomp_elem e = {0};
        if (is_atom(ch)) {
            int v;
            if (strcmp(ch->atom, "0") == 0) {
                e.kind = ELZ_D_WILD;
            } else if (parse_int(ch->atom, &v)) {
                e.kind = ELZ_D_COUNT;
                e.count = v;
            } else {
                e.kind = ELZ_D_LIT;
                e.lit = dup(c, ch->atom);
            }
        } else {
            const elz_sx *first = ch->head;
            if (is_atom(first) && first->atom[0] == '*') {
                e.kind = ELZ_D_SET;
                set_from_list(c, ch, &e.set, &e.set_n);
            } else if (is_atom(first) && first->atom[0] == '/') {
                e.kind = ELZ_D_TAG;
                e.tags = tagmask_from_list(c, ch);
            } else {
                perr(c, "unexpected list in decomposition");
            }
        }
        elems[k++] = e;
    }
    *out = elems;
    *out_n = k;
}

/* --- reassembly parts (literals + numeric references) --- */

static void parse_parts(pctx *c, const elz_sx *first, elz_rpart **out, int *out_n)
{
    int n = 0;
    for (const elz_sx *a = first; a != NULL; a = a->next) {
        if (is_atom(a)) {
            n++;
        }
    }
    elz_rpart *parts = elz_arena_alloc(c->a, (size_t)n * sizeof(*parts));
    if (parts == NULL && n > 0) {
        perr(c, "out of memory");
        *out = NULL;
        *out_n = 0;
        return;
    }
    int k = 0;
    for (const elz_sx *a = first; a != NULL; a = a->next) {
        if (!is_atom(a)) {
            continue;
        }
        parts[k].last_input = atom_eq(a, "LAST");
        if (parts[k].last_input) {
            c->s->has_context = true;
            parts[k].lit = NULL;
            parts[k].ref = 0;
        } else {
            int v;
            if (parse_int(a->atom, &v)) {
                parts[k].lit = NULL;
                parts[k].ref = v;
            } else {
                parts[k].lit = dup(c, a->atom);
                parts[k].ref = 0;
            }
        }
        k++;
    }
    *out = parts;
    *out_n = k;
}

static const char *redirect_target(pctx *c, const elz_sx *list)
{
    const elz_sx *first = list->head;
    if (!is_atom(first) || first->atom[0] != '=') {
        perr(c, "expected '=KEYWORD' redirect");
        return dup(c, "");
    }
    if (first->atom[1] != '\0') {
        return dup(c, first->atom + 1);
    }
    if (is_atom(first->next)) {
        return dup(c, first->next->atom);
    }
    perr(c, "redirect missing keyword");
    return dup(c, "");
}

static void parse_reasm(pctx *c, const elz_sx *list, elz_reasm *out)
{
    memset(out, 0, sizeof(*out));
    const elz_sx *first = list->head;
    if (atom_eq(first, "NEWKEY")) {
        out->kind = ELZ_R_NEWKEY;
    } else if (atom_eq(first, "PRE")) {
        out->kind = ELZ_R_PRE;
        const elz_sx *tmpl = first->next;    /* (template) */
        const elz_sx *redir = tmpl ? tmpl->next : NULL; /* (=KEYWORD) */
        if (tmpl == NULL || tmpl->is_list == false || redir == NULL || !redir->is_list) {
            perr(c, "malformed PRE reassembly");
            return;
        }
        parse_parts(c, tmpl->head, &out->parts, &out->nparts);
        for (int i = 0; i < out->nparts; ++i) {
            if (out->parts[i].last_input) {
                perr(c, "LAST is not allowed in a PRE template");
                break;
            }
        }
        out->redirect = redirect_target(c, redir);
    } else if (is_atom(first) && first->atom[0] == '=') {
        out->kind = ELZ_R_REF;
        out->redirect = redirect_target(c, list);
    } else {
        out->kind = ELZ_R_NORMAL;
        parse_parts(c, first, &out->parts, &out->nparts);
    }
}

/* --- rules --- */

static void parse_rule(pctx *c, const elz_sx *list, elz_rule *out)
{
    memset(out, 0, sizeof(*out));
    if (c->rule_counter >= ELZ_MAX_RULES) {
        perr(c, "too many rules");
        return;
    }
    out->rule_id = c->rule_counter++;

    const elz_sx *first = list->head;
    if (is_atom(first) && first->atom[0] == '=') {
        /* Bare redirect rule, e.g. (=WHAT): synthesize a catch-all decomp. */
        elz_decomp_elem *d = elz_arena_alloc(c->a, sizeof(*d));
        elz_reasm *r = elz_arena_alloc(c->a, sizeof(*r));
        if (d == NULL || r == NULL) {
            perr(c, "out of memory");
            return;
        }
        d->kind = ELZ_D_WILD;
        d->count = 0;
        d->lit = NULL;
        d->set = NULL;
        d->set_n = 0;
        d->tags = 0;
        memset(r, 0, sizeof(*r));
        r->kind = ELZ_R_REF;
        r->redirect = redirect_target(c, list);
        out->decomp = d;
        out->ndecomp = 1;
        out->reasm = r;
        out->nreasm = 1;
        return;
    }

    if (first == NULL || !first->is_list) {
        perr(c, "rule must start with a decomposition pattern");
        return;
    }
    parse_decomp(c, first, &out->decomp, &out->ndecomp);

    int nre = 0;
    for (const elz_sx *re = first->next; re != NULL; re = re->next) {
        nre++;
    }
    elz_reasm *arr = elz_arena_alloc(c->a, (size_t)nre * sizeof(*arr));
    if (arr == NULL && nre > 0) {
        perr(c, "out of memory");
        return;
    }
    int k = 0;
    for (const elz_sx *re = first->next; re != NULL; re = re->next) {
        if (!re->is_list) {
            perr(c, "reassembly must be a list");
            return;
        }
        parse_reasm(c, re, &arr[k++]);
    }
    out->reasm = arr;
    out->nreasm = k;
}

/* --- keyword entry --- */

static void parse_keyword(pctx *c, const elz_sx *list, elz_keyword *kw)
{
    memset(kw, 0, sizeof(*kw));
    const elz_sx *ch = list->head;
    if (!is_atom(ch)) {
        perr(c, "keyword entry must start with a word");
        return;
    }
    kw->word = dup(c, ch->atom);
    ch = ch->next;

    if (atom_eq(ch, "=")) {
        ch = ch->next;
        if (!is_atom(ch)) {
            perr(c, "substitution missing word");
            return;
        }
        kw->subst = dup(c, ch->atom);
        ch = ch->next;
    }

    int rank;
    if (is_atom(ch) && parse_int(ch->atom, &rank)) {
        kw->rank = rank;
        ch = ch->next;
    }

    if (atom_eq(ch, "DLIST")) {
        ch = ch->next;
        if (ch == NULL || !ch->is_list) {
            perr(c, "DLIST must be followed by a tag list");
            return;
        }
        kw->tags = tagmask_from_list(c, ch);
        ch = ch->next;
    }

    int nrules = 0;
    for (const elz_sx *r = ch; r != NULL; r = r->next) {
        nrules++;
    }
    if (nrules > 0) {
        elz_rule *rules = elz_arena_alloc(c->a, (size_t)nrules * sizeof(*rules));
        if (rules == NULL) {
            perr(c, "out of memory");
            return;
        }
        int k = 0;
        for (const elz_sx *r = ch; r != NULL; r = r->next) {
            if (!r->is_list) {
                perr(c, "rule must be a list");
                return;
            }
            parse_rule(c, r, &rules[k++]);
        }
        kw->rules = rules;
        kw->nrules = k;
        kw->is_keyword = true;
    }
}

/* --- memory entry --- */

static void parse_memory(pctx *c, const elz_sx *list)
{
    const elz_sx *ch = list->head->next; /* skip MEMORY */
    if (!is_atom(ch)) {
        perr(c, "MEMORY must name a keyword");
        return;
    }
    c->s->mem_keyword = dup(c, ch->atom);
    ch = ch->next;

    int nmem = 0;
    for (const elz_sx *m = ch; m != NULL; m = m->next) {
        nmem++;
    }
    elz_memrule *mem = elz_arena_alloc(c->a, (size_t)nmem * sizeof(*mem));
    if (mem == NULL && nmem > 0) {
        perr(c, "out of memory");
        return;
    }
    int k = 0;
    for (const elz_sx *m = ch; m != NULL; m = m->next) {
        if (!m->is_list) {
            perr(c, "memory transform must be a list");
            return;
        }
        /* Split atoms at '=' into decomposition and reassembly. */
        const elz_sx *eq = NULL;
        int nd = 0;
        for (const elz_sx *a = m->head; a != NULL; a = a->next) {
            if (atom_eq(a, "=")) {
                eq = a;
                break;
            }
            nd++;
        }
        if (eq == NULL) {
            perr(c, "memory transform missing '='");
            return;
        }
        elz_decomp_elem *d = elz_arena_alloc(c->a, (size_t)nd * sizeof(*d));
        if (d == NULL && nd > 0) {
            perr(c, "out of memory");
            return;
        }
        int di = 0;
        for (const elz_sx *a = m->head; a != eq; a = a->next) {
            if (!is_atom(a)) {
                perr(c, "memory transform decomposition must use atoms");
                return;
            }
            elz_decomp_elem e = {0};
            if (strcmp(a->atom, "0") == 0) {
                e.kind = ELZ_D_WILD;
            } else {
                e.kind = ELZ_D_LIT;
                e.lit = dup(c, a->atom);
            }
            d[di++] = e;
        }
        mem[k].decomp = d;
        mem[k].ndecomp = di;
        parse_parts(c, eq->next, &mem[k].parts, &mem[k].nparts);
        for (int i = 0; i < mem[k].nparts; ++i) {
            if (mem[k].parts[i].last_input) {
                perr(c, "LAST is not allowed in a MEMORY transform");
                return;
            }
        }
        k++;
    }
    c->s->mem = mem;
    c->s->nmem = k;
    if (k > 0) {
        if (c->rule_counter >= ELZ_MAX_RULES) {
            perr(c, "too many rules");
            return;
        }
        c->s->mem_cursor_id = c->rule_counter++;
    }
}

/* --- dictionary hash --- */

static size_t hash_word(const char *s)
{
    size_t h = 2166136261u;
    for (; *s != '\0'; ++s) {
        h ^= (unsigned char)*s;
        h *= 16777619u;
    }
    return h;
}

static bool build_dict(pctx *c)
{
    size_t nb = 16;
    while (nb < (size_t)c->s->nkeys * 2 + 1) {
        nb <<= 1;
    }
    c->s->nbuckets = nb;
    c->s->buckets = elz_arena_alloc(c->a, nb * sizeof(*c->s->buckets));
    if (c->s->buckets == NULL) {
        perr(c, "out of memory");
        return false;
    }
    for (size_t i = 0; i < nb; ++i) {
        c->s->buckets[i] = NULL;
    }
    for (int i = 0; i < c->s->nkeys; ++i) {
        const elz_keyword *kw = &c->s->keys[i];
        size_t b = hash_word(kw->word) & (nb - 1);
        struct elz_dict_node *node = elz_arena_alloc(c->a, sizeof(*node));
        if (node == NULL) {
            perr(c, "out of memory");
            return false;
        }
        node->kw = kw;
        node->next = c->s->buckets[b];
        c->s->buckets[b] = node;
    }
    return true;
}

const elz_keyword *elz_script_lookup(const elz_script *s, const char *word)
{
    if (s->nbuckets == 0) {
        return NULL;
    }
    size_t b = hash_word(word) & (s->nbuckets - 1);
    for (const struct elz_dict_node *n = s->buckets[b]; n != NULL; n = n->next) {
        if (strcmp(n->kw->word, word) == 0) {
            return n->kw;
        }
    }
    return NULL;
}

/* --- top level --- */

static const char *join_atoms(pctx *c, const elz_sx *a)
{
    char buf[512];
    size_t n = 0;
    bool first = true;
    for (; a != NULL; a = a->next) {
        if (!is_atom(a)) {
            continue;
        }
        if (!first && n < sizeof(buf) - 1) {
            buf[n++] = ' ';
        }
        first = false;
        for (const char *p = a->atom; *p != '\0' && n < sizeof(buf) - 1; ++p) {
            buf[n++] = *p;
        }
    }
    buf[n] = '\0';
    return dup(c, buf);
}

elz_status elz_script_parse(const char *text, size_t len, elz_script **out, char *err,
                            size_t errlen)
{
    if (text == NULL || out == NULL) {
        return ELZ_ERR_INVALID;
    }
    *out = NULL;

    elz_arena *a = elz_arena_create(0);
    if (a == NULL) {
        return ELZ_ERR_NOMEM;
    }
    elz_script *s = elz_arena_alloc(a, sizeof(*s));
    if (s == NULL) {
        elz_arena_destroy(a);
        return ELZ_ERR_NOMEM;
    }
    memset(s, 0, sizeof(*s));
    s->arena = a;

    elz_arena *tmp = elz_arena_create(0);
    if (tmp == NULL) {
        elz_arena_destroy(a);
        return ELZ_ERR_NOMEM;
    }

    elz_sx *root = elz_sexpr_parse(text, len, tmp, err, errlen);
    if (root == NULL) {
        elz_arena_destroy(tmp);
        elz_arena_destroy(a);
        return ELZ_ERR_PARSE;
    }

    pctx c = {.a = a, .s = s, .rule_counter = 0, .failed = false, .err = err, .errlen = errlen};

    /* Count keyword entries to size the dictionary array. */
    int nkeys = 0;
    int index = 0;
    const elz_sx *memform = NULL;
    for (const elz_sx *f = root->head; f != NULL; f = f->next, ++index) {
        if (index == 0) {
            continue; /* greeting */
        }
        if (is_atom(f)) {
            continue; /* START */
        }
        if (f->head == NULL) {
            continue; /* () end marker */
        }
        if (atom_eq(f->head, "MEMORY")) {
            memform = f;
            continue;
        }
        if (atom_eq(f->head, "GOODBYE") || atom_eq(f->head, "ПРОЩАНИЕ") ||
            atom_eq(f->head, "LANG")) {
            continue; /* farewell / language line, not a keyword */
        }
        nkeys++;
    }

    s->keys = elz_arena_alloc(a, (size_t)nkeys * sizeof(*s->keys));
    if (s->keys == NULL && nkeys > 0) {
        elz_arena_destroy(tmp);
        elz_arena_destroy(a);
        return ELZ_ERR_NOMEM;
    }

    index = 0;
    int ki = 0;
    for (const elz_sx *f = root->head; f != NULL && !c.failed; f = f->next, ++index) {
        if (index == 0) {
            s->greeting = join_atoms(&c, f->head);
            continue;
        }
        if (is_atom(f) || f->head == NULL || atom_eq(f->head, "MEMORY")) {
            continue;
        }
        if (atom_eq(f->head, "GOODBYE") || atom_eq(f->head, "ПРОЩАНИЕ")) {
            s->farewell = join_atoms(&c, f->head->next);
            continue;
        }
        if (atom_eq(f->head, "LANG")) {
            s->lang = join_atoms(&c, f->head->next);
            continue;
        }
        parse_keyword(&c, f, &s->keys[ki++]);
    }
    s->nkeys = ki;

    if (!c.failed && memform != NULL) {
        parse_memory(&c, memform);
    }
    if (!c.failed) {
        s->nrules_total = c.rule_counter;
        if (!build_dict(&c)) {
            c.failed = true;
        }
    }
    if (!c.failed) {
        s->none = elz_script_lookup(s, "NONE");
        if (s->greeting == NULL) {
            s->greeting = dup(&c, "");
        }
    }

    elz_arena_destroy(tmp);

    if (c.failed) {
        elz_arena_destroy(a);
        return ELZ_ERR_PARSE;
    }
    *out = s;
    return ELZ_OK;
}

void elz_script_free(elz_script *script)
{
    if (script == NULL) {
        return;
    }
    elz_arena *a = script->arena;
    elz_arena_destroy(a);
}
