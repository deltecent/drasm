/* Unit tests for the token scanner (spec §11). */
#include "drasm/scanner.h"
#include "test_util.h"

#include <string.h>

/* Scan `src` into up to `max` tokens; returns count (excluding the final EOF,
 * which is stored at toks[count]). */
static unsigned lex(const char *src, drasm_token_t *toks, unsigned max)
{
    drasm_scanner_t s;
    drasm_scanner_init(&s, src, strlen(src));
    unsigned n = 0;
    for (;;) {
        drasm_token_t t;
        drasm_scan(&s, &t);
        if (n < max)
            toks[n] = t;
        if (t.kind == DTOK_EOF)
            break;
        n++;
    }
    return n;
}

static void test_basic_identifier_and_special(void)
{
    drasm_token_t t[8];
    unsigned n = lex("START: MVI A,5\r\n", t, 8);
    /* START : MVI A , 5 CR LF  -> 8 tokens */
    CHECK_EQ_INT(n, 8);
    CHECK_EQ_INT(t[0].kind, DTOK_IDEN);
    CHECK(strcmp((char *)t[0].text, "START") == 0);
    CHECK_EQ_INT(t[1].kind, DTOK_SPECL);
    CHECK_EQ_INT(t[1].ch, ':');
    CHECK_EQ_INT(t[2].kind, DTOK_IDEN);
    CHECK(strcmp((char *)t[2].text, "MVI") == 0);
    CHECK_EQ_INT(t[3].kind, DTOK_IDEN);
    CHECK(strcmp((char *)t[3].text, "A") == 0);
    CHECK_EQ_INT(t[4].kind, DTOK_SPECL);
    CHECK_EQ_INT(t[4].ch, ',');
    CHECK_EQ_INT(t[5].kind, DTOK_NUMB);
    CHECK_EQ_INT(t[5].value, 5);
    CHECK_EQ_INT(t[6].ch, '\r');
    CHECK_EQ_INT(t[7].ch, '\n');
}

static void test_case_folding_outside_strings(void)
{
    drasm_token_t t[4];
    lex("mov a,b", t, 4);
    CHECK(strcmp((char *)t[0].text, "MOV") == 0); /* folded */
    CHECK(strcmp((char *)t[1].text, "A") == 0);
    CHECK(strcmp((char *)t[3].text, "B") == 0);
}

static void test_dollar_stripping(void)
{
    drasm_token_t t[4];
    lex("FO$O 12$34H", t, 4);
    CHECK_EQ_INT(t[0].kind, DTOK_IDEN);
    CHECK(strcmp((char *)t[0].text, "FOO") == 0);
    CHECK_EQ_INT(t[1].kind, DTOK_NUMB);
    CHECK_EQ_INT(t[1].value, 0x1234);
}

static void test_radix_conversions(void)
{
    struct { const char *s; uint16_t v; char err; } cases[] = {
        {"0FFH", 0x00FF, 0}, {"0ffh", 0x00FF, 0}, {"1234H", 0x1234, 0},
        {"377O", 0377, 0},   {"377Q", 0377, 0},   {"1101B", 13, 0},
        {"123D", 123, 0},    {"99", 99, 0},       {"0", 0, 0},
        {"0BH", 0x0B, 0},    {"10B", 2, 0},       {"0B", 0, 0},
        /* digit >= radix -> V, but value still computed mod 65536 */
        {"9B", 'V', 'V'},    {"8O", 'V', 'V'},    {"1G", 1, 0}, /* G ends number */
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        drasm_token_t t[4];
        lex(cases[i].s, t, 4);
        CHECK_EQ_INT(t[0].kind, DTOK_NUMB);
        CHECK_EQ_INT(t[0].err, cases[i].err);
        if (cases[i].err == 0)
            CHECK_EQ_INT(t[0].value, cases[i].v);
    }
    /* "1G": G is not a hex digit, so the number is "1" (decimal) then IDEN "G" */
    drasm_token_t t[4];
    unsigned n = lex("1G", t, 4);
    CHECK_EQ_INT(n, 2);
    CHECK_EQ_INT(t[0].value, 1);
    CHECK_EQ_INT(t[1].kind, DTOK_IDEN);
    CHECK(strcmp((char *)t[1].text, "G") == 0);
}

static void test_strings(void)
{
    drasm_token_t t[4];
    lex("'Hello'", t, 4);
    CHECK_EQ_INT(t[0].kind, DTOK_STRNG);
    CHECK_EQ_INT(t[0].len, 5);
    CHECK(memcmp(t[0].text, "Hello", 5) == 0);

    /* No case folding inside strings. */
    lex("'aB'", t, 4);
    CHECK_EQ_INT(t[0].len, 2);
    CHECK(memcmp(t[0].text, "aB", 2) == 0);

    /* Doubled quote collapses to one. */
    lex("'it''s'", t, 4);
    CHECK_EQ_INT(t[0].len, 4);
    CHECK(memcmp(t[0].text, "it's", 4) == 0);

    /* Unterminated at CR -> 'O'. */
    lex("'oops\r\n", t, 4);
    CHECK_EQ_INT(t[0].kind, DTOK_STRNG);
    CHECK_EQ_INT(t[0].err, 'O');
}

static void test_comments(void)
{
    drasm_token_t t[8];
    /* ';' comment: only CR/LF survive as tokens. */
    unsigned n = lex("NOP ; a comment\r\n", t, 8);
    CHECK_EQ_INT(n, 3); /* NOP CR LF */
    CHECK(strcmp((char *)t[0].text, "NOP") == 0);
    CHECK_EQ_INT(t[1].ch, '\r');
    CHECK_EQ_INT(t[2].ch, '\n');

    /* '*' in column 1 is a comment. */
    n = lex("* whole line comment\r\n", t, 8);
    CHECK_EQ_INT(n, 2); /* CR LF */
    CHECK_EQ_INT(t[0].ch, '\r');

    /* '*' after leading blanks is still column-1 (last significant char = LF). */
    n = lex("   * still a comment\r\n", t, 8);
    CHECK_EQ_INT(n, 2);
    CHECK_EQ_INT(t[0].ch, '\r');

    /* '*' after a real token is the multiply operator, not a comment. */
    n = lex("2*3", t, 8);
    CHECK_EQ_INT(n, 3);
    CHECK_EQ_INT(t[0].value, 2);
    CHECK_EQ_INT(t[1].kind, DTOK_SPECL);
    CHECK_EQ_INT(t[1].ch, '*');
    CHECK_EQ_INT(t[2].value, 3);
}

static void test_bang_is_special_not_eol_flush(void)
{
    /* '!' comes back as a SPECL token (the parser treats it as a statement
     * separator); it does NOT reset the column-1 state the way LF does. */
    drasm_token_t t[8];
    unsigned n = lex("A ! *B", t, 8);
    /* A '!' '*' B  -> '*' is multiply because last significant char was '!' */
    CHECK_EQ_INT(n, 4);
    CHECK_EQ_INT(t[1].ch, '!');
    CHECK_EQ_INT(t[2].kind, DTOK_SPECL);
    CHECK_EQ_INT(t[2].ch, '*');
    CHECK(strcmp((char *)t[3].text, "B") == 0);
}

static void test_eof_marker(void)
{
    drasm_token_t t[4];
    /* 0x1A terminates the stream. */
    unsigned n = lex("NOP\x1A trailing junk", t, 4);
    CHECK_EQ_INT(n, 1);
    CHECK(strcmp((char *)t[0].text, "NOP") == 0);
    CHECK_EQ_INT(t[1].kind, DTOK_EOF);
}

static void test_accumulator_overflow(void)
{
    /* A 70-char identifier overflows ACMAX(64): 'O' error, length wraps. */
    char buf[80];
    memset(buf, 'A', 70);
    buf[70] = 0;
    drasm_token_t t[2];
    lex(buf, t, 2);
    CHECK_EQ_INT(t[0].kind, DTOK_IDEN);
    CHECK_EQ_INT(t[0].err, 'O');
}

int main(void)
{
    test_basic_identifier_and_special();
    test_case_folding_outside_strings();
    test_dollar_stripping();
    test_radix_conversions();
    test_strings();
    test_comments();
    test_bang_is_special_not_eol_flush();
    test_eof_marker();
    test_accumulator_overflow();
    TEST_MAIN_RETURN();
}
