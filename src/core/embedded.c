/* SPDX-License-Identifier: GPL-3.0-or-later */
/* embedded.c — accessor over the generated embedded script data. */
#include "core/embedded.h"

/* Defined by the generated build/gen/scripts_embedded.c (see Makefile). */
extern const unsigned char elz_core_doctor_script[];
extern const size_t elz_core_doctor_script_len;

const char *elz_core_builtin_doctor_text(size_t *len_out)
{
    if (len_out != NULL) {
        *len_out = elz_core_doctor_script_len;
    }
    return (const char *)elz_core_doctor_script;
}
