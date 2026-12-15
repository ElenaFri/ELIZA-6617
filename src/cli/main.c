/* SPDX-License-Identifier: GPL-3.0-or-later */
/* main.c — ELIZA 6617 terminal entry point.
 *
 * Milestone 1 (foundation): prints the banner, version, and build info, then
 * exits. The conversational engine arrives in Milestone 2 and the interactive
 * REPL with slash-commands and signal handling in Milestone 4.
 */
#include <stdio.h>

#include "eliza/eliza.h"
#include "eliza/ext.h"

#include "cli/banner.h"

int main(void)
{
    elz_cli_print_banner(stdout);
    printf("%s\n", elz_version_string());
    printf("%s\n\n", elz_ext_build_info());
    printf("Foundation build (Milestone 1).\n");
    printf("The conversational engine arrives in Milestone 2;\n");
    printf("the interactive REPL in Milestone 4.\n");
    return 0;
}
