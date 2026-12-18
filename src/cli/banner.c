/* SPDX-License-Identifier: GPL-3.0-or-later */
/* banner.c — the ELIZA 6617 terminal banner (ASCII only, teletype spirit). */
#include "cli/banner.h"

void elz_cli_print_banner(FILE *out, const char *script_label, const char *tagline)
{
    fputs("============================================================\n"
          "            E L I Z A   6 6 1 7       ( ",
          out);
    fprintf(out, "%s )\n", script_label);
    fprintf(out, "    %s\n", tagline);
    fputs("============================================================\n", out);
}
