/* SPDX-License-Identifier: GPL-3.0-or-later */
/* banner.c — the ELIZA 6617 terminal banner (ASCII frame, teletype spirit).
 * Lines are centred by display width (UTF-8 code points), so the localized
 * script label and tagline stay centred in French and Russian too. */
#include "cli/banner.h"

#include <stdio.h>

#define ELZ_BANNER_WIDTH 60

/* Count display columns, i.e. UTF-8 code points (continuation bytes 10xxxxxx
 * are not counted). Fine for the Latin/Cyrillic text used here; no wide CJK. */
static size_t display_width(const char *s)
{
    size_t width = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; ++p) {
        if ((*p & 0xC0) != 0x80) {
            width++;
        }
    }
    return width;
}

static void print_centered(FILE *out, const char *text)
{
    size_t width = display_width(text);
    size_t pad = width < ELZ_BANNER_WIDTH ? (ELZ_BANNER_WIDTH - width) / 2 : 0;
    for (size_t i = 0; i < pad; ++i) {
        fputc(' ', out);
    }
    fputs(text, out);
    fputc('\n', out);
}

void elz_cli_print_banner(FILE *out, const char *script_label, const char *tagline)
{
    char rule[ELZ_BANNER_WIDTH + 1];
    for (size_t i = 0; i < ELZ_BANNER_WIDTH; ++i) {
        rule[i] = '=';
    }
    rule[ELZ_BANNER_WIDTH] = '\0';

    char title[128];
    snprintf(title, sizeof(title), "E L I Z A   6 6 1 7       ( %s )", script_label);

    fprintf(out, "%s\n", rule);
    print_centered(out, title);
    print_centered(out, tagline);
    fprintf(out, "%s\n", rule);
}
