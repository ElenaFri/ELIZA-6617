/* SPDX-License-Identifier: GPL-3.0-or-later */
/* cstr.h — tiny character helpers (no <ctype.h>, so the engine stays freestanding
 * for the WebAssembly build). ELIZA works in an ASCII upper-case alphabet. */
#ifndef ELZ_CORE_CSTR_H
#define ELZ_CORE_CSTR_H

#include <stdbool.h>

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
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
           c == '\'';
}

static inline char elz_upper(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

#endif /* ELZ_CORE_CSTR_H */
