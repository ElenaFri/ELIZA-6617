/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Freestanding <stdlib.h> shim for the wasm32 build (see docs/08-webassembly.md).
 * Declarations only; definitions live in src/wasm/wasm_rt.c. */
#ifndef ELZ_WASM_SHIM_STDLIB_H
#define ELZ_WASM_SHIM_STDLIB_H

#include <stddef.h>

void *malloc(size_t n);
void free(void *p);

#endif /* ELZ_WASM_SHIM_STDLIB_H */
