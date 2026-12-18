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
    CHECK(elz_is_word_char('-'));  /* joins French forms (peut-être) */
    CHECK(elz_is_word_char((char)0xC3)); /* UTF-8 lead byte is a word byte */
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

    /* elz_fold: ASCII upper + UTF-8 Latin-1 accents + the œ ligature, in place */
    {
        char ascii[] = "abz9-";
        elz_fold(ascii, 5);
        CHECK_EQ_STR(ascii, "ABZ9-");

        char cafe[] = {'c', 'a', 'f', (char)0xC3, (char)0xA9, 0}; /* café */
        elz_fold(cafe, 5);
        CHECK_EQ_INT((unsigned char)cafe[0], 'C');
        CHECK_EQ_INT((unsigned char)cafe[3], 0xC3);
        CHECK_EQ_INT((unsigned char)cafe[4], 0x89); /* é -> É */

        char oe[] = {(char)0xC5, (char)0x93, 0}; /* œ */
        elz_fold(oe, 2);
        CHECK_EQ_INT((unsigned char)oe[1], 0x92); /* œ -> Œ */

        char div[] = {(char)0xC3, (char)0xB7, 0}; /* ÷ is not a letter: unchanged */
        elz_fold(div, 2);
        CHECK_EQ_INT((unsigned char)div[1], 0xB7);

        /* Russian Cyrillic: да -> ДА (both letters in the 0xD0 0xB0..0xBF range) */
        char da[] = {(char)0xD0, (char)0xB4, (char)0xD0, (char)0xB0, 0};
        elz_fold(da, 4);
        CHECK_EQ_INT((unsigned char)da[1], 0x94); /* д U+0434 -> Д U+0414 */
        CHECK_EQ_INT((unsigned char)da[3], 0x90); /* а U+0430 -> А U+0410 */

        /* я (0xD1 0x8F) -> Я (0xD0 0xAF): lead byte drops from 0xD1 to 0xD0 */
        char ya[] = {(char)0xD1, (char)0x8F, 0};
        elz_fold(ya, 2);
        CHECK_EQ_INT((unsigned char)ya[0], 0xD0);
        CHECK_EQ_INT((unsigned char)ya[1], 0xAF);

        /* ё (0xD1 0x91) -> Ё (0xD0 0x81), its own mapping */
        char yo[] = {(char)0xD1, (char)0x91, 0};
        elz_fold(yo, 2);
        CHECK_EQ_INT((unsigned char)yo[0], 0xD0);
        CHECK_EQ_INT((unsigned char)yo[1], 0x81);

        /* already upper-case А (0xD0 0x90) is left untouched (0xD0 false branch) */
        char a_up[] = {(char)0xD0, (char)0x90, 0};
        elz_fold(a_up, 2);
        CHECK_EQ_INT((unsigned char)a_up[1], 0x90);

        /* a 0xD1 char outside а..я/ё (џ, 0xD1 0x9F) is left untouched */
        char dzhe[] = {(char)0xD1, (char)0x9F, 0};
        elz_fold(dzhe, 2);
        CHECK_EQ_INT((unsigned char)dzhe[0], 0xD1);
        CHECK_EQ_INT((unsigned char)dzhe[1], 0x9F);
    }

    TEST_REPORT("cstr");
    return TEST_RESULT();
}
