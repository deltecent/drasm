/* Unit tests for the expression evaluator (spec §13). */
#include "drasm/expr.h"
#include "test_util.h"

#include <string.h>

/* Evaluate `src` with an empty symbol table; return the result struct. */
static drasm_eval_result_t eval(const char *src)
{
    drasm_scanner_t s;
    drasm_scanner_init(&s, src, strlen(src));
    drasm_symtab_t syms;
    drasm_symtab_init(&syms);
    drasm_eval_result_t r;
    drasm_eval(&s, &syms, 0, NULL, NULL, &r);
    drasm_symtab_free(&syms);
    return r;
}

static void test_arithmetic_and_precedence(void)
{
    CHECK_EQ_INT(eval("10+20").value, 30);
    CHECK_EQ_INT(eval("2*3+4").value, 10);   /* (2*3)+4 */
    CHECK_EQ_INT(eval("2+3*4").value, 14);   /* 2+(3*4) */
    CHECK_EQ_INT(eval("10h+37Q").value, 0x10 + 037);
    CHECK_EQ_INT(eval("(2+3)*4").value, 20);
    CHECK_EQ_INT(eval("100/7").value, 14);
    CHECK_EQ_INT(eval("100 MOD 7").value, 2);
    /* a MOD b * c SHL d -> ((a MOD b) * c) SHL d  (all priority 80, L-to-R) */
    CHECK_EQ_INT(eval("17 MOD 5 * 3 SHL 1").value, ((17 % 5) * 3) << 1);
}

static void test_unsigned_16bit_wrap(void)
{
    CHECK_EQ_INT(eval("0-1").value, 0xFFFF);
    CHECK_EQ_INT(eval("-1").value, 0xFFFF);        /* unary minus */
    CHECK_EQ_INT(eval("+5").value, 5);             /* unary plus */
    CHECK_EQ_INT(eval("0FFFFH+2").value, 1);       /* wrap mod 65536 */
    CHECK_EQ_INT(eval("NOT 0").value, 0xFFFF);
    CHECK_EQ_INT(eval("NOT 0FFH").value, 0xFF00);
}

static void test_logical_and_shifts(void)
{
    CHECK_EQ_INT(eval("0F0H AND 3FH").value, 0x30);
    CHECK_EQ_INT(eval("0F0H OR 0FH").value, 0xFF);
    CHECK_EQ_INT(eval("0FFH XOR 0FH").value, 0xF0);
    CHECK_EQ_INT(eval("1 SHL 8").value, 0x100);
    CHECK_EQ_INT(eval("0FF00H SHR 8").value, 0xFF);
    /* mixed precedence: 'a OR b AND NOT c' -> a OR (b AND (NOT c)) */
    CHECK_EQ_INT(eval("1 OR 6 AND NOT 4").value, (1 | (6 & (~4 & 0xFFFF))));
}

static void test_string_operands(void)
{
    /* 1-char string -> low byte (ASCII) */
    CHECK_EQ_INT(eval("'A'").value, 0x41);
    /* 2-char string 'AB' -> first char LOW byte (source §13) = 0x4241 */
    drasm_eval_result_t r = eval("'AB'");
    CHECK_EQ_INT(r.value, 0x4241);
    CHECK_EQ_INT(r.err, 0);
    /* string used in arithmetic */
    CHECK_EQ_INT(eval("('a' and 5fh) + '0'").value, (('a' & 0x5f) + '0'));
}

static void test_dollar_is_current_pc(void)
{
    drasm_scanner_t s;
    drasm_scanner_init(&s, "$+2", 3);
    drasm_symtab_t syms;
    drasm_symtab_init(&syms);
    drasm_eval_result_t r;
    drasm_eval(&s, &syms, 0x1234, NULL, NULL, &r);
    CHECK_EQ_INT(r.value, 0x1236);
    drasm_symtab_free(&syms);
}

static void test_symbol_resolution(void)
{
    drasm_scanner_t s;
    drasm_symtab_t syms;
    drasm_symtab_init(&syms);
    drasm_symbol_t *l1 = drasm_sym_intern(&syms, "L1");
    l1->type = DSYM_PLABEL;
    l1->value = 0x0030;

    drasm_scanner_init(&s, "L1/3", 4);
    drasm_eval_result_t r;
    drasm_eval(&s, &syms, 0, NULL, NULL, &r);
    CHECK_EQ_INT(r.value, 0x0030 / 3);
    CHECK_EQ_INT(r.err, 0);
    CHECK_EQ_INT(r.undefined, 0);

    /* first sighting of an unknown symbol -> entered, value 0, 'P' (phase) */
    drasm_scanner_init(&s, "NOPE+1", 6);
    drasm_eval(&s, &syms, 0, NULL, NULL, &r);
    CHECK_EQ_INT(r.value, 1);
    CHECK_EQ_INT(r.err, 'P');
    CHECK_EQ_INT(r.undefined, 1);

    /* a symbol already in the table but still undefined -> 'U' */
    drasm_symbol_t *u = drasm_sym_intern(&syms, "KNOWNU");
    CHECK(u != NULL && u->type == DSYM_UNDEF);
    drasm_scanner_init(&s, "KNOWNU+2", 8);
    drasm_eval(&s, &syms, 0, NULL, NULL, &r);
    CHECK_EQ_INT(r.value, 2);
    CHECK_EQ_INT(r.err, 'U');
    CHECK_EQ_INT(r.undefined, 1);

    drasm_symtab_free(&syms);
}

static void test_terminators(void)
{
    /* comma stops evaluation and is reported */
    drasm_scanner_t s;
    drasm_scanner_init(&s, "5,6", 3);
    drasm_symtab_t syms;
    drasm_symtab_init(&syms);
    drasm_eval_result_t r;
    drasm_eval(&s, &syms, 0, NULL, NULL, &r);
    CHECK_EQ_INT(r.value, 5);
    CHECK_EQ_INT(r.terminator, ',');
    /* second operand */
    drasm_eval(&s, &syms, 0, NULL, NULL, &r);
    CHECK_EQ_INT(r.value, 6);
    CHECK_EQ_INT(r.terminator, 0); /* EOF */

    /* CR terminates */
    drasm_scanner_init(&s, "9\r\n", 3);
    drasm_eval(&s, &syms, 0, NULL, NULL, &r);
    CHECK_EQ_INT(r.value, 9);
    CHECK_EQ_INT(r.terminator, '\r');

    /* empty operand */
    drasm_scanner_init(&s, ",", 1);
    drasm_eval(&s, &syms, 0, NULL, NULL, &r);
    CHECK_EQ_INT(r.empty, 1);
    CHECK_EQ_INT(r.terminator, ',');

    drasm_symtab_free(&syms);
}

static void test_errors(void)
{
    /* unbalanced parens */
    CHECK_EQ_INT(eval("(1+2").err, 'E');
    CHECK_EQ_INT(eval("1+2)").err, 'E');
    /* two operands in a row */
    CHECK_EQ_INT(eval("3 4").err, 'E');
    /* trailing operator */
    CHECK_EQ_INT(eval("5+").err, 'E');
    /* divide by zero */
    CHECK_EQ_INT(eval("5/0").err, 'E');
    /* forwarded value error from a bad digit */
    CHECK_EQ_INT(eval("9B").err, 'V');
}

int main(void)
{
    test_arithmetic_and_precedence();
    test_unsigned_16bit_wrap();
    test_logical_and_shifts();
    test_string_operands();
    test_dollar_is_current_pc();
    test_symbol_resolution();
    test_terminators();
    test_errors();
    TEST_MAIN_RETURN();
}
