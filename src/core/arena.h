/* SPDX-License-Identifier: GPL-3.0-or-later */
/* arena.h — region allocator for immutable script data.
 *
 * Script data is a large graph of small, immutable nodes with a single shared
 * lifetime. Bump-allocating them from an arena makes teardown O(1) (one call
 * frees everything) and removes a whole class of leak/use-after-free bugs.
 * See docs/03-architecture.md §4.1.
 */
#ifndef ELZ_CORE_ARENA_H
#define ELZ_CORE_ARENA_H

#include <stddef.h>

typedef struct elz_arena elz_arena;

/* Create an arena. `block_size` is the default payload per block; pass 0 for a
 * sensible default. Returns NULL on allocation failure. */
elz_arena *elz_arena_create(size_t block_size);

/* Free the arena and every allocation made from it. NULL-safe. */
void elz_arena_destroy(elz_arena *arena);

/* Allocate `size` bytes, suitably aligned for any object. Pointers remain
 * stable for the lifetime of the arena. Returns NULL on allocation failure. */
void *elz_arena_alloc(elz_arena *arena, size_t size);

/* Duplicate a NUL-terminated string into the arena. NULL-safe on `s`. */
char *elz_arena_strdup(elz_arena *arena, const char *s);

/* Total number of bytes handed out so far (useful for tests/diagnostics). */
size_t elz_arena_total_allocated(const elz_arena *arena);

#endif /* ELZ_CORE_ARENA_H */
