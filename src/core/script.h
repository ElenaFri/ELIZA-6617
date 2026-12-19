/* SPDX-License-Identifier: GPL-3.0-or-later */
/* script.h — in-memory model of a parsed ELIZA script (internal to core).
 *
 * The model is immutable after parsing and allocated from the script's arena.
 * See docs/02-script-format.md §9 and docs/01-eliza-engine.md. */
#ifndef ELZ_CORE_SCRIPT_H
#define ELZ_CORE_SCRIPT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/arena.h"

#define ELZ_MAX_RULES 512 /* upper bound on round-robin cursor slots */
#define ELZ_MAX_TAGS 32   /* tag classes fit in a uint32 bitmask      */

typedef uint32_t elz_tagmask;

/* --- Decomposition --- */
typedef enum {
    ELZ_D_WILD, /* 0  : zero or more words           */
    ELZ_D_COUNT, /* n  : exactly n words             */
    ELZ_D_LIT,  /* literal word                      */
    ELZ_D_SET,  /* (* a b ...) any one of these      */
    ELZ_D_TAG   /* (/T ...) any word tagged T        */
} elz_decomp_kind;

typedef struct {
    elz_decomp_kind kind;
    int count;                /* ELZ_D_COUNT */
    const char *lit;          /* ELZ_D_LIT   */
    const char *const *set;   /* ELZ_D_SET   */
    int set_n;
    elz_tagmask tags;         /* ELZ_D_TAG   */
} elz_decomp_elem;

/* --- Reassembly --- */
typedef enum {
    ELZ_R_NORMAL, /* literal/ref template          */
    ELZ_R_NEWKEY, /* abandon keyword, try next     */
    ELZ_R_REF,    /* (=KEYWORD) redirection        */
    ELZ_R_PRE     /* PRE (template) (=KEYWORD)     */
} elz_reasm_kind;

typedef struct {
    const char *lit; /* literal word, or NULL for a reference/context marker */
    int ref;         /* 1-based decomposition component index */
    bool last_input; /* expands to the quoted previous normalized input phrase */
} elz_rpart;

typedef struct {
    elz_reasm_kind kind;
    elz_rpart *parts; /* ELZ_R_NORMAL and ELZ_R_PRE template */
    int nparts;
    const char *redirect; /* ELZ_R_REF / ELZ_R_PRE target keyword */
} elz_reasm;

typedef struct {
    elz_decomp_elem *decomp;
    int ndecomp;
    elz_reasm *reasm;
    int nreasm;
    int rule_id; /* index into the session cursor array */
} elz_rule;

/* --- Dictionary entry (keyword, substitution, and/or tag member) --- */
typedef struct elz_keyword {
    const char *word;
    const char *subst; /* substitution, or NULL        */
    int rank;
    bool is_keyword;   /* has rules -> goes on keystack */
    elz_tagmask tags;  /* tag classes this word belongs to */
    elz_rule *rules;
    int nrules;
} elz_keyword;

/* --- Memory transform: decomposition '=' reassembly --- */
typedef struct {
    elz_decomp_elem *decomp;
    int ndecomp;
    elz_rpart *parts;
    int nparts;
} elz_memrule;

struct elz_dict_node {
    const elz_keyword *kw;
    struct elz_dict_node *next;
};

struct elz_script {
    elz_arena *arena;
    const char *greeting;
    const char *farewell; /* optional (GOODBYE ...) line; NULL if unset */
    const char *lang;     /* optional (LANG ...) code (e.g. "fr"); NULL if unset */
    bool has_context;     /* script uses the LAST reassembly marker */

    elz_keyword *keys;
    int nkeys;

    struct elz_dict_node **buckets;
    size_t nbuckets;

    const char *tagnames[ELZ_MAX_TAGS];
    int ntags;

    const elz_keyword *none; /* NONE fallback keyword     */

    const char *mem_keyword;
    elz_memrule *mem;
    int nmem;
    int mem_cursor_id; /* cursor slot for memory rotation */

    int nrules_total; /* number of cursor slots in use */
};

/* Look up a word in the dictionary; returns NULL if absent. */
const elz_keyword *elz_script_lookup(const elz_script *s, const char *word);

#endif /* ELZ_CORE_SCRIPT_H */
