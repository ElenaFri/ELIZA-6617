/* SPDX-License-Identifier: GPL-3.0-or-later */
/* version.h — ELIZA 6617 version information (public API). */
#ifndef ELIZA_VERSION_H
#define ELIZA_VERSION_H

#define ELIZA_6617_VERSION_MAJOR 1
#define ELIZA_6617_VERSION_MINOR 0
#define ELIZA_6617_VERSION_PATCH 0
#define ELIZA_6617_VERSION_STRING "1.0.0"

/* Returns a static, human-readable version string, e.g. "ELIZA 6617 0.1.0". */
const char *elz_version_string(void);

#endif /* ELIZA_VERSION_H */
