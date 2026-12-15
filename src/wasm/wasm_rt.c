/* SPDX-License-Identifier: GPL-3.0-or-later */
/* wasm_rt.c — tiny freestanding runtime for the wasm32 build ONLY.
 *
 * The WebAssembly target is freestanding (no libc), so we supply the handful of
 * primitives the engine uses: the mem and str helpers and a bump allocator over
 * linear memory. `free` is a no-op: the browser creates one script + session
 * for the page's lifetime, so nothing churns. Compiled only by the `wasm` build
 * (never into the native libraries); -fno-builtin stops these loops from being
 * lowered back into self-calls. See docs/08-webassembly.md. */
#include <stddef.h>
#include <stdint.h>

/* --- memory --- */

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

/* --- strings --- */

size_t strlen(const char *s)
{
    const char *p = s;
    while (*p != '\0') {
        ++p;
    }
    return (size_t)(p - s);
}

int strcmp(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

/* --- allocator: bump over linear memory, growing as needed --- */

extern unsigned char __heap_base;
static unsigned char *g_bump = 0;

static void grow_to(uintptr_t top)
{
    uintptr_t cur = (uintptr_t)__builtin_wasm_memory_size(0) * 65536u;
    if (top > cur) {
        uintptr_t pages = (top - cur + 65535u) / 65536u;
        (void)__builtin_wasm_memory_grow(0, (size_t)pages);
    }
}

void *malloc(size_t n)
{
    if (g_bump == 0) {
        g_bump = &__heap_base;
    }
    uintptr_t p = ((uintptr_t)g_bump + 15u) & ~(uintptr_t)15u;
    uintptr_t top = p + n;
    grow_to(top);
    g_bump = (unsigned char *)top;
    return (void *)p;
}

void free(void *p)
{
    (void)p;
}
