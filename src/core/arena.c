/* SPDX-License-Identifier: GPL-3.0-or-later */
/* arena.c — region allocator. See arena.h and docs/03-architecture.md §4.1. */
#include "core/arena.h"

#include <stdlib.h>
#include <string.h>

#include "core/alloc.h"

#define ELZ_ARENA_DEFAULT_BLOCK ((size_t)(16 * 1024))
#define ELZ_ARENA_ALIGN (_Alignof(max_align_t))

struct block {
    struct block *next;
    size_t capacity; /* usable bytes in `data` */
    size_t used;
    unsigned char data[];
};

struct elz_arena {
    struct block *head; /* most recently allocated block */
    size_t block_size;  /* default payload size for new blocks */
    size_t total;       /* total bytes handed out */
};

static size_t align_up(size_t n, size_t align)
{
    return (n + (align - 1)) & ~(align - 1);
}

static struct block *block_new(size_t payload)
{
    struct block *b = ELZ_MALLOC(sizeof(*b) + payload);
    if (b == NULL) {
        return NULL;
    }
    b->next = NULL;
    b->capacity = payload;
    b->used = 0;
    return b;
}

elz_arena *elz_arena_create(size_t block_size)
{
    elz_arena *arena = ELZ_MALLOC(sizeof(*arena));
    if (arena == NULL) {
        return NULL;
    }
    arena->block_size = block_size != 0 ? block_size : ELZ_ARENA_DEFAULT_BLOCK;
    arena->total = 0;
    arena->head = block_new(arena->block_size);
    if (arena->head == NULL) {
        free(arena);
        return NULL;
    }
    return arena;
}

void elz_arena_destroy(elz_arena *arena)
{
    if (arena == NULL) {
        return;
    }
    struct block *b = arena->head;
    while (b != NULL) {
        struct block *next = b->next;
        free(b);
        b = next;
    }
    free(arena);
}

void *elz_arena_alloc(elz_arena *arena, size_t size)
{
    if (arena == NULL) {
        return NULL;
    }
    ELZ_ARENA_FAILPOINT();
    if (size == 0) {
        size = 1;
    }
    size_t need = align_up(size, ELZ_ARENA_ALIGN);

    struct block *b = arena->head;
    if (b->used + need > b->capacity) {
        /* Oversized requests get their own block; otherwise a fresh default. */
        size_t payload = need > arena->block_size ? need : arena->block_size;
        struct block *nb = block_new(payload);
        if (nb == NULL) {
            return NULL;
        }
        nb->next = arena->head;
        arena->head = nb;
        b = nb;
    }

    void *p = b->data + b->used;
    b->used += need;
    arena->total += need;
    return p;
}

char *elz_arena_strdup(elz_arena *arena, const char *s)
{
    if (s == NULL) {
        return NULL;
    }
    size_t n = strlen(s) + 1;
    char *p = elz_arena_alloc(arena, n);
    if (p != NULL) {
        memcpy(p, s, n);
    }
    return p;
}

size_t elz_arena_total_allocated(const elz_arena *arena)
{
    return arena != NULL ? arena->total : 0;
}
