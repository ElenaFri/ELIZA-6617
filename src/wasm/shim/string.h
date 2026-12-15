/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Freestanding <string.h> shim for the wasm32 build (see docs/08-webassembly.md).
 * Declarations only; definitions live in src/wasm/wasm_rt.c. This header is on
 * the include path for the `wasm` target alone, never the native build. */
#ifndef ELZ_WASM_SHIM_STRING_H
#define ELZ_WASM_SHIM_STRING_H

#include <stddef.h>

void *memcpy(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
void *memmove(void *dst, const void *src, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);

#endif /* ELZ_WASM_SHIM_STRING_H */
