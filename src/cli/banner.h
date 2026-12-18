/* SPDX-License-Identifier: GPL-3.0-or-later */
/* banner.h — ELIZA 6617 terminal banner (CLI-internal). */
#ifndef ELZ_CLI_BANNER_H
#define ELZ_CLI_BANNER_H

#include <stdio.h>

/* Print the ELIZA 6617 banner to `out`, with `tagline` as the subtitle line
 * (localised by the caller). */
void elz_cli_print_banner(FILE *out, const char *tagline);

#endif /* ELZ_CLI_BANNER_H */
