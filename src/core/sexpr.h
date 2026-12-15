/* SPDX-License-Identifier: GPL-3.0-or-later */
/* sexpr.h — S-expression reader producing a simple tree.
 *
 * The script format is a Lisp-like series of parenthesised forms with ';'
 * line comments (see docs/02-script-format.md). This reader turns text into a
 * tree of atoms and lists; the parser (parser.c) interprets that tree. Nodes
 * are allocated from the caller-provided arena. */
#ifndef ELZ_CORE_SEXPR_H
#define ELZ_CORE_SEXPR_H

#include <stdbool.h>
#include <stddef.h>

#include "core/arena.h"

typedef struct elz_sx {
    bool is_list;
    const char *atom;    /* valid when !is_list (NUL-terminated, arena-owned) */
    struct elz_sx *head; /* first child, when is_list                         */
    struct elz_sx *next; /* next sibling                                      */
    int line;
} elz_sx;

/* Parse all top-level forms in `text`. Returns a synthetic list node whose
 * children are the top-level forms, or NULL on error (err receives
 * "line:col: message"). */
elz_sx *elz_sexpr_parse(const char *text, size_t len, elz_arena *arena, char *err,
                        size_t errlen);

#endif /* ELZ_CORE_SEXPR_H */
