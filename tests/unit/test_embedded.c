/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_embedded.c — verifies the script-embedding pipeline. */
#include "harness.h"

#include "core/embedded.h"

#include <string.h>

int main(void)
{
    size_t len = 0;
    const char *text = elz_core_builtin_doctor_text(&len);

    CHECK(text != NULL);
    CHECK(len > 0);
    CHECK_EQ_INT(strlen(text), (long)len);

    /* The embedded script must contain the DOCTOR greeting line. */
    CHECK(strstr(text, "HOW DO YOU DO") != NULL);

    /* len_out is optional */
    CHECK(elz_core_builtin_doctor_text(NULL) != NULL);

    TEST_REPORT("embedded");
    return TEST_RESULT();
}
