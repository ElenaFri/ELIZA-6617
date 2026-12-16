/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_version.c — unit tests for version/status strings. */
#include "harness.h"

#include "eliza/eliza.h"

#include <string.h>

int main(void)
{
    const char *v = elz_version_string();
    CHECK(v != NULL);
    CHECK(strstr(v, "ELIZA 6617") != NULL);
    CHECK(strstr(v, ELIZA_6617_VERSION_STRING) != NULL);

    CHECK_EQ_STR(elz_status_string(ELZ_OK), "ok");
    CHECK(elz_status_string(ELZ_ERR_IO) != NULL);
    CHECK(elz_status_string(ELZ_ERR_PARSE) != NULL);
    CHECK(elz_status_string(ELZ_ERR_NOMEM) != NULL);
    CHECK(elz_status_string(ELZ_ERR_INVALID) != NULL);
    CHECK(strstr(elz_status_string((elz_status)999), "unknown") != NULL);

    TEST_REPORT("version");
    return TEST_RESULT();
}
