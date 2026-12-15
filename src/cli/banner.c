/* SPDX-License-Identifier: GPL-3.0-or-later */
/* banner.c — terminal banner. A richer retro banner arrives in Milestone 4. */
#include "cli/banner.h"

void elz_cli_print_banner(FILE *out)
{
    fputs("==============================================\n"
          "            E L I Z A   6 6 1 7\n"
          "   a restoration of Weizenbaum's 1966 ELIZA\n"
          "==============================================\n",
          out);
}
