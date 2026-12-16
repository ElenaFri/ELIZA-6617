/* SPDX-License-Identifier: GPL-3.0-or-later */
/* script_loader.c — load an external script file and hand it to the core parser.
 *
 * This is an extension (file I/O is not part of the historical core): the core
 * only knows how to parse a script that is already in memory. See ext.h and
 * docs/07-roadmap.md (Milestone 5). */
#include "eliza/ext.h"

#include <stdio.h>
#include <stdlib.h>

#include "eliza/eliza.h"

static elz_status io_fail(FILE *f, char *err, size_t errlen, const char *what,
                          const char *path)
{
    if (f != NULL) {
        fclose(f);
    }
    if (err != NULL && errlen > 0) {
        snprintf(err, errlen, "%s '%s'", what, path);
    }
    return ELZ_ERR_IO;
}

elz_status elz_ext_load_script_file(const char *path, elz_script **out, char *err,
                                    size_t errlen)
{
    if (path == NULL || out == NULL) {
        return ELZ_ERR_INVALID;
    }
    *out = NULL;

    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return io_fail(NULL, err, errlen, "cannot open", path);
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        return io_fail(f, err, errlen, "cannot read", path);
    }
    long size = ftell(f);
    if (size < 0) {
        return io_fail(f, err, errlen, "cannot size", path);
    }
    rewind(f);

    char *buf = malloc((size_t)size + 1);
    if (buf == NULL) {
        fclose(f);
        return ELZ_ERR_NOMEM;
    }
    size_t n = fread(buf, 1, (size_t)size, f);
    fclose(f);
    buf[n] = '\0';

    elz_status st = elz_script_parse(buf, n, out, err, errlen);
    free(buf);
    return st;
}
