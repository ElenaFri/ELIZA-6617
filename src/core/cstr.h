/* SPDX-License-Identifier: GPL-3.0-or-later */
/* cstr.h — tiny character helpers (no <ctype.h>, so the engine stays freestanding
 * for the WebAssembly build).
 *
 * The engine is byte-oriented and case-folds tokens to an upper-case alphabet.
 * ASCII works as it always has; for UTF-8 input (e.g. a French script) bytes
 * with the high bit set are treated as word characters so multi-byte letters
 * stay inside a token, and elz_fold() additionally upper-cases the Latin-1
 * accented letters and the Russian Cyrillic letters. Pure-ASCII input is folded
 * exactly as before, so the historical (ASCII) DOCTOR script remains
 * byte-for-byte faithful. */
#ifndef ELZ_CORE_CSTR_H
#define ELZ_CORE_CSTR_H

#include <stdbool.h>
#include <stddef.h>

static inline bool elz_is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

static inline bool elz_is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static inline bool elz_is_word_char(char c)
{
    /* High-bit bytes (UTF-8 lead/continuation) count as word bytes so accented
     * letters are not split off as delimiters. The hyphen joins French forms
     * (peut-être, est-ce, parlez-moi); the historical ASCII script has no
     * word-internal hyphens, so this does not affect the fidelity gate. */
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
           c == '\'' || c == '-' || ((unsigned char)c & 0x80u) != 0;
}

static inline char elz_upper(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

/* Upper-case `n` bytes in place:
 *   - ASCII a-z;
 *   - the Latin-1 accented letters à..þ, UTF-8 0xC3 0xA0..0xBE (uppercase
 *     0xC3 0x80..0x9E — the same 0x20 bit as ASCII; 0xB7 is '÷', skipped);
 *   - the œ ligature (0xC5 0x93 -> 0x92);
 *   - the Russian Cyrillic letters а..я and ё: а..п are 0xD0 0xB0..0xBF -> А..П
 *     0xD0 0x90..0x9F (same 0x20 bit); р..я are 0xD1 0x80..0x8F -> Р..Я
 *     0xD0 0xA0..0xAF (the lead byte drops to 0xD0); ё 0xD1 0x91 -> Ё 0xD0 0x81.
 * Pure-ASCII tokens stay identical to elz_upper()-per-byte. */
static inline void elz_fold(char *s, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 'a' && c <= 'z') {
            s[i] = (char)(c - 'a' + 'A');
        } else if (c == 0xC3u && i + 1 < n) {
            unsigned char d = (unsigned char)s[i + 1];
            if (d >= 0xA0u && d <= 0xBEu && d != 0xB7u) {
                s[i + 1] = (char)(d & 0xDFu); /* clear 0x20: lower -> upper */
            }
            ++i; /* continuation byte handled; skip it */
        } else if (c == 0xC5u && i + 1 < n) {
            if ((unsigned char)s[i + 1] == 0x93u) {
                s[i + 1] = (char)0x92u; /* œ U+0153 -> Œ U+0152 (French ligature) */
            }
            ++i;
        } else if (c == 0xD0u && i + 1 < n) {
            unsigned char d = (unsigned char)s[i + 1];
            if (d >= 0xB0u) {
                s[i + 1] = (char)(d & 0xDFu); /* Cyrillic а..п -> А..П */
            }
            ++i;
        } else if (c == 0xD1u && i + 1 < n) {
            unsigned char d = (unsigned char)s[i + 1];
            if (d <= 0x8Fu) {
                s[i] = (char)0xD0u;
                s[i + 1] = (char)(d + 0x20u); /* Cyrillic р..я -> Р..Я */
            } else if (d == 0x91u) {
                s[i] = (char)0xD0u;
                s[i + 1] = (char)0x81u; /* ё -> Ё */
            }
            ++i;
        }
    }
}

#endif /* ELZ_CORE_CSTR_H */
