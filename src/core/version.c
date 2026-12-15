/* SPDX-License-Identifier: GPL-3.0-or-later */
/* version.c — version and status strings. See docs/03-architecture.md. */
#include "eliza/eliza.h"
#include "eliza/version.h"

const char *elz_version_string(void)
{
    return "ELIZA 6617 " ELIZA_6617_VERSION_STRING;
}

const char *elz_status_string(elz_status status)
{
    switch (status) {
    case ELZ_OK:
        return "ok";
    case ELZ_ERR_IO:
        return "I/O error";
    case ELZ_ERR_PARSE:
        return "parse error";
    case ELZ_ERR_NOMEM:
        return "out of memory";
    case ELZ_ERR_INVALID:
        return "invalid argument or state";
    }
    return "unknown error";
}
