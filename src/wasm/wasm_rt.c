/* SPDX-License-Identifier: GPL-3.0-or-later */
/* wasm_rt.c — tiny freestanding runtime shims for the wasm32 build ONLY.
 *
 * The WebAssembly target is freestanding (no libc). The compiler may still emit
 * calls to a handful of memory primitives, so we provide minimal definitions.
 * This file is compiled only by the `wasm` build (never into the native
 * libraries), so it cannot clash with the host libc. Compiled with
 * -fno-builtin so these loops are not lowered back into self-calls.
 * See docs/08-webassembly.md. Unused shims are removed by --gc-sections.
 */
#include <stddef.h>

void *memcpy(void *dst, const void *src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    for (size_t i = 0; i < n; ++i) {
        d[i] = s[i];
    }
    return dst;
}

void *memset(void *dst, int c, size_t n)
{
    unsigned char *d = dst;
    for (size_t i = 0; i < n; ++i) {
        d[i] = (unsigned char)c;
    }
    return dst;
}

void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    if (d < s) {
        for (size_t i = 0; i < n; ++i) {
            d[i] = s[i];
        }
    } else {
        for (size_t i = n; i > 0; --i) {
            d[i - 1] = s[i - 1];
        }
    }
    return dst;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *x = a;
    const unsigned char *y = b;
    for (size_t i = 0; i < n; ++i) {
        if (x[i] != y[i]) {
            return (int)x[i] - (int)y[i];
        }
    }
    return 0;
}
