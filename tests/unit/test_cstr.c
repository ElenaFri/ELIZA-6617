/* SPDX-License-Identifier: GPL-3.0-or-later */
/* test_cstr.c — the freestanding character helpers (core/cstr.h).
 *
 * These tiny inline predicates back the tokenizer and the S-expression reader.
 * Each is exercised across every branch of its condition chain so the engine's
 * ASCII handling is pinned down (and fully covered). */
#include "harness.h"

#include "core/cstr.h"

int main(void)
{
    /* elz_is_space: every whitespace form is true; anything else is false. */
    CHECK(elz_is_space(' '));
    CHECK(elz_is_space('\t'));
    CHECK(elz_is_space('\n'));
    CHECK(elz_is_space('\r'));
    CHECK(elz_is_space('\f'));
    CHECK(elz_is_space('\v'));
    CHECK(!elz_is_space('a'));
    CHECK(!elz_is_space('0'));

    /* elz_is_digit: boundaries of the 0-9 range. */
    CHECK(elz_is_digit('0'));
    CHECK(elz_is_digit('9'));
    CHECK(!elz_is_digit('/')); /* just below '0' */
    CHECK(!elz_is_digit(':')); /* just above '9' */
    CHECK(!elz_is_digit('a'));

    /* elz_is_word_char: letters (both cases), digits, and the apostrophe. */
    CHECK(elz_is_word_char('A'));
    CHECK(elz_is_word_char('Z'));
    CHECK(elz_is_word_char('a'));
    CHECK(elz_is_word_char('z'));
    CHECK(elz_is_word_char('5'));
    CHECK(elz_is_word_char('\''));
    CHECK(!elz_is_word_char('-'));
    CHECK(!elz_is_word_char(' '));
    CHECK(!elz_is_word_char('@')); /* just below 'A'  */
    CHECK(!elz_is_word_char('[')); /* just above 'Z'  */
    CHECK(!elz_is_word_char('`')); /* just below 'a'  */
    CHECK(!elz_is_word_char('{')); /* just above 'z'  */
    CHECK(!elz_is_word_char('/')); /* just below '0'  */
    CHECK(!elz_is_word_char(':')); /* just above '9'  */

    /* elz_upper: lowercase maps up; everything else is unchanged. */
    CHECK_EQ_INT(elz_upper('a'), 'A');
    CHECK_EQ_INT(elz_upper('z'), 'Z');
    CHECK_EQ_INT(elz_upper('A'), 'A');
    CHECK_EQ_INT(elz_upper('0'), '0');
    CHECK_EQ_INT(elz_upper('-'), '-');
    CHECK_EQ_INT(elz_upper('`'), '`'); /* just below 'a' */
    CHECK_EQ_INT(elz_upper('{'), '{'); /* just above 'z' */

    TEST_REPORT("cstr");
    return TEST_RESULT();
}
