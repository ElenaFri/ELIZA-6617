/* SPDX-License-Identifier: GPL-3.0-or-later */
/* sexpr.c — S-expression reader. See sexpr.h. */
#include "core/sexpr.h"

#include <stddef.h>

#include "core/cstr.h"

typedef struct {
    const char *p;
    const char *end;
    int line;
    int col;
    char *err;
    size_t errlen;
    bool failed;
    elz_arena *arena;
} reader;

static void fail(reader *r, const char *msg)
{
    if (r->failed) {
        return;
    }
    r->failed = true;
    if (r->err != NULL && r->errlen > 0) {
        /* Minimal "line:col: message" formatting without stdio. */
        char buf[128];
        size_t n = 0;
        int vals[2] = {r->line, r->col};
        for (int v = 0; v < 2; ++v) {
            char tmp[16];
            int t = 0;
            int x = vals[v];
            if (x < 0) {
                x = 0;
            }
            do {
                tmp[t++] = (char)('0' + (x % 10));
                x /= 10;
            } while (x != 0 && t < (int)sizeof(tmp));
            while (t > 0 && n < sizeof(buf) - 1) {
                buf[n++] = tmp[--t];
            }
            if (v == 0 && n < sizeof(buf) - 1) {
                buf[n++] = ':';
            }
        }
        if (n < sizeof(buf) - 2) {
            buf[n++] = ':';
            buf[n++] = ' ';
        }
        for (const char *m = msg; *m != '\0' && n < sizeof(buf) - 1; ++m) {
            buf[n++] = *m;
        }
        buf[n] = '\0';
        size_t i = 0;
        for (; i < r->errlen - 1 && buf[i] != '\0'; ++i) {
            r->err[i] = buf[i];
        }
        r->err[i] = '\0';
    }
}

static void advance(reader *r)
{
    if (r->p >= r->end) {
        return;
    }
    if (*r->p == '\n') {
        r->line++;
        r->col = 1;
    } else {
        r->col++;
    }
    r->p++;
}

static void skip_ws(reader *r)
{
    while (r->p < r->end) {
        char c = *r->p;
        if (c == ';') {
            while (r->p < r->end && *r->p != '\n') {
                advance(r);
            }
        } else if (elz_is_space(c)) {
            advance(r);
        } else {
            break;
        }
    }
}

static bool is_structural(char c)
{
    return c == '(' || c == ')' || c == ';';
}

static elz_sx *node_new(reader *r, bool is_list)
{
    elz_sx *n = elz_arena_alloc(r->arena, sizeof(*n));
    if (n == NULL) {
        fail(r, "out of memory");
        return NULL;
    }
    n->is_list = is_list;
    n->atom = NULL;
    n->head = NULL;
    n->next = NULL;
    n->line = r->line;
    return n;
}

static elz_sx *read_form(reader *r);

/* Read the children of a list until the matching ')'. */
static elz_sx *read_list(reader *r)
{
    elz_sx *list = node_new(r, true);
    if (list == NULL) {
        return NULL;
    }
    elz_sx **tail = &list->head;
    for (;;) {
        skip_ws(r);
        if (r->p >= r->end) {
            fail(r, "unexpected end of input inside list");
            return NULL;
        }
        if (*r->p == ')') {
            advance(r);
            return list;
        }
        elz_sx *child = read_form(r);
        if (child == NULL) {
            return NULL;
        }
        *tail = child;
        tail = &child->next;
    }
}

static elz_sx *read_atom(reader *r)
{
    elz_sx *n = node_new(r, false);
    if (n == NULL) {
        return NULL;
    }
    char buf[128];
    size_t len = 0;
    while (r->p < r->end && !elz_is_space(*r->p) && !is_structural(*r->p)) {
        if (len < sizeof(buf) - 1) {
            buf[len++] = *r->p;
        }
        advance(r);
    }
    buf[len] = '\0';
    elz_fold(buf, len); /* upper-case ASCII + UTF-8 Latin-1 accents */
    char *copy = elz_arena_strdup(r->arena, buf);
    if (copy == NULL) {
        fail(r, "out of memory");
        return NULL;
    }
    n->atom = copy;
    return n;
}

static elz_sx *read_form(reader *r)
{
    skip_ws(r);
    if (r->p >= r->end) {
        return NULL;
    }
    if (*r->p == '(') {
        advance(r);
        return read_list(r);
    }
    if (*r->p == ')') {
        fail(r, "unexpected ')'");
        return NULL;
    }
    return read_atom(r);
}

elz_sx *elz_sexpr_parse(const char *text, size_t len, elz_arena *arena, char *err,
                        size_t errlen)
{
    reader r = {.p = text,
                .end = text + len,
                .line = 1,
                .col = 1,
                .err = err,
                .errlen = errlen,
                .failed = false,
                .arena = arena};

    elz_sx *root = node_new(&r, true);
    if (root == NULL) {
        return NULL;
    }
    elz_sx **tail = &root->head;
    for (;;) {
        skip_ws(&r);
        if (r.p >= r.end) {
            break;
        }
        if (*r.p == ')') {
            fail(&r, "unexpected ')'");
            return NULL;
        }
        elz_sx *form = read_form(&r);
        if (form == NULL) {
            return NULL;
        }
        *tail = form;
        tail = &form->next;
    }
    return r.failed ? NULL : root;
}
