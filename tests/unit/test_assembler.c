/* Unit tests for the two-pass driver + code generation (spec §12/§14). */
#include "drasm/assembler.h"
#include "test_util.h"

#include <string.h>

/* Capture emitted bytes in emission order (addresses may be non-sequential). */
typedef struct {
    uint16_t addr[8192];
    uint8_t  byte[8192];
    unsigned n;
} log_t;

static void log_emit(void *ctx, uint16_t a, uint8_t b)
{
    log_t *L = ctx;
    if (L->n < 8192) {
        L->addr[L->n] = a;
        L->byte[L->n] = b;
        L->n++;
    }
}

static drasm_asm_result_t run_opts(const char *src, log_t *L,
                                   drasm_symtab_t *syms,
                                   const drasm_asmopts_t *opts)
{
    L->n = 0;
    drasm_asm_result_t r;
    memset(&r, 0, sizeof r);
    drasm_assemble(src, strlen(src), log_emit, L, NULL, syms, &r, opts);
    return r;
}

/* Default (ASM 2.0) run: NULL opts. */
static drasm_asm_result_t run(const char *src, log_t *L, drasm_symtab_t *syms)
{
    return run_opts(src, L, syms, NULL);
}

/* Assert the emitted byte stream equals `exp` (length n). */
static void check_bytes(const log_t *L, const uint8_t *exp, unsigned n)
{
    CHECK_EQ_INT(L->n, n);
    for (unsigned i = 0; i < n && i < L->n; i++)
        CHECK_EQ_INT(L->byte[i], exp[i]);
}

static void test_encodings(void)
{
    static const char *src =
        "\tMOV A,B\r\n"
        "\tMOV M,C\r\n"
        "\tMVI M,5\r\n"
        "\tLXI H,1234H\r\n"
        "\tDAD B\r\n"
        "\tPUSH PSW\r\n"
        "\tPOP D\r\n"
        "\tJMP 1234H\r\n"
        "\tJNZ 5678H\r\n"
        "\tRST 1\r\n"
        "\tADD M\r\n"
        "\tINR M\r\n"
        "\tINX SP\r\n"
        "\tLDAX B\r\n"
        "\tSTAX D\r\n"
        "\tIN 10H\r\n"
        "\tRNZ\r\n"
        "\tADI 12H\r\n"
        "\tEND\r\n";
    static const uint8_t exp[] = {
        0x78,             /* MOV A,B */
        0x71,             /* MOV M,C */
        0x36, 0x05,       /* MVI M,5 */
        0x21, 0x34, 0x12, /* LXI H,1234H */
        0x09,             /* DAD B */
        0xF5,             /* PUSH PSW */
        0xD1,             /* POP D */
        0xC3, 0x34, 0x12, /* JMP 1234H */
        0xC2, 0x78, 0x56, /* JNZ 5678H */
        0xCF,             /* RST 1 */
        0x86,             /* ADD M */
        0x34,             /* INR M */
        0x33,             /* INX SP */
        0x0A,             /* LDAX B */
        0x12,             /* STAX D */
        0xDB, 0x10,       /* IN 10H */
        0xC0,             /* RNZ */
        0xC6, 0x12,       /* ADI 12H */
    };
    log_t L;
    drasm_asm_result_t r = run(src, &L, NULL);
    check_bytes(&L, exp, sizeof exp);
    CHECK_EQ_INT(r.errors, 0);
    /* first byte at address 0, stream is sequential */
    CHECK_EQ_INT(L.addr[0], 0);
    CHECK_EQ_INT(L.addr[1], 1);
}

static void test_labels_forward_ref_org(void)
{
    static const char *src =
        "\tORG 100H\r\n"
        "START:\tJMP DONE\r\n"
        "\tMVI A,5\r\n"
        "DONE:\tRET\r\n"
        "\tEND START\r\n";
    static const uint8_t exp[] = {
        0xC3, 0x05, 0x01, /* JMP DONE (DONE=0105) */
        0x3E, 0x05,       /* MVI A,5 */
        0xC9,             /* RET */
    };
    log_t L;
    drasm_symtab_t syms;
    drasm_symtab_init(&syms);
    drasm_asm_result_t r = run(src, &L, &syms);
    check_bytes(&L, exp, sizeof exp);
    CHECK_EQ_INT(r.errors, 0);
    CHECK_EQ_INT(L.addr[0], 0x0100);
    CHECK_EQ_INT(r.start_addr, 0x0100); /* END START */
    CHECK_EQ_INT(r.next_addr, 0x0106);

    drasm_symbol_t *st = drasm_sym_find(&syms, "START");
    drasm_symbol_t *dn = drasm_sym_find(&syms, "DONE");
    CHECK(st && st->value == 0x0100);
    CHECK(dn && dn->value == 0x0105);
    drasm_symtab_free(&syms);
}

static void test_data_directives(void)
{
    static const char *src =
        "VAL\tEQU\t5\r\n"
        "\tORG 0\r\n"
        "DAT:\tDB 1,2,'AB',VAL+3\r\n"
        "\tDW 1234H,DAT\r\n"
        "\tDS 4\r\n"
        "\tDB 0FFH\r\n"
        "\tEND\r\n";
    /* DB emits 01 02 41 42 08; DW emits 34 12 00 00; DS reserves 4 (no bytes);
     * DB 0FFH emits FF at 000D. */
    static const uint8_t exp[] = {
        0x01, 0x02, 0x41, 0x42, 0x08, /* DB 1,2,'AB',VAL+3 */
        0x34, 0x12, 0x00, 0x00,       /* DW 1234H, DAT */
        0xFF,                         /* DB 0FFH after DS 4 */
    };
    log_t L;
    drasm_symtab_t syms;
    drasm_symtab_init(&syms);
    drasm_asm_result_t r = run(src, &L, &syms);
    check_bytes(&L, exp, sizeof exp);
    CHECK_EQ_INT(r.errors, 0);
    /* the last byte lands at 000D (DS created a 4-byte gap after addr 8) */
    CHECK_EQ_INT(L.addr[9], 0x000D);
    CHECK_EQ_INT(r.next_addr, 0x000E);
    drasm_symbol_t *v = drasm_sym_find(&syms, "VAL");
    drasm_symbol_t *d = drasm_sym_find(&syms, "DAT");
    CHECK(v && v->value == 5);
    CHECK(d && d->value == 0);
    drasm_symtab_free(&syms);
}

static void test_conditional_assembly(void)
{
    static const char *src =
        "TRUE\tEQU\t0FFFFH\r\n"
        "\tIF TRUE\r\n"
        "\tMVI A,1\r\n"
        "\tENDIF\r\n"
        "\tIF 0\r\n"
        "\tMVI A,2\r\n"
        "\tENDIF\r\n"
        "\tRET\r\n"
        "\tEND\r\n";
    static const uint8_t exp[] = {
        0x3E, 0x01, /* MVI A,1 (IF TRUE assembled) */
        0xC9,       /* RET (MVI A,2 skipped by IF 0) */
    };
    log_t L;
    drasm_asm_result_t r = run(src, &L, NULL);
    check_bytes(&L, exp, sizeof exp);
    CHECK_EQ_INT(r.errors, 0);
    CHECK_EQ_INT(r.next_addr, 0x0003);
}

static void test_undefined_symbol_error(void)
{
    static const char *src = "\tMVI A,UNDEF\r\n\tEND\r\n";
    log_t L;
    drasm_asm_result_t r = run(src, &L, NULL);
    /* still emits 3E 00 but flags the undefined reference on pass 1 */
    CHECK_EQ_INT(L.n, 2);
    CHECK_EQ_INT(L.byte[0], 0x3E);
    CHECK_EQ_INT(L.byte[1], 0x00);
    CHECK(r.errors >= 1);
}

static void test_mnemonic_in_operand(void)
{
    /* MOV used as an operand value evaluates to its opcode byte 40H (§3). */
    static const char *src = "\tDB MOV\r\n\tEND\r\n";
    log_t L;
    drasm_asm_result_t r = run(src, &L, NULL);
    CHECK_EQ_INT(L.n, 1);
    CHECK_EQ_INT(L.byte[0], 0x40);
    CHECK_EQ_INT(r.errors, 0);
}

static void test_rst_out_of_range(void)
{
    /* Valid RST 0..7 -> C7H|(n<<3); out-of-range n>=8 flags V and emits the
     * genuine 2.0 error-path artifact byte 0x56|((n&1)<<3)|((n&4)<<3), which
     * depends only on bits 0 and 2 of n (golden RSTPROBE). */
    static const char *src =
        "\tRST 7\r\n"   /* valid  -> FF */
        "\tRST 8\r\n"   /* n&1=0 n&4=0 -> 56, V */
        "\tRST 9\r\n"   /* n&1=1        -> 5E, V */
        "\tRST 12\r\n"  /* n&4=4        -> 76, V */
        "\tRST 13\r\n"  /* n&1=1 n&4=4  -> 7E, V */
        "\tEND\r\n";
    static const uint8_t exp[] = { 0xFF, 0x56, 0x5E, 0x76, 0x7E };
    log_t L;
    drasm_asm_result_t r = run(src, &L, NULL);
    check_bytes(&L, exp, sizeof exp);
    CHECK(r.errors >= 4); /* four V errors, one per out-of-range RST */
}

/* ASM 2.0 IF bug vs --asm21 fix: 2.0 tests only bit 0, so an even nonzero
 * condition is FALSE and the body is skipped; --asm21 does a full nonzero test
 * and assembles it. */
static void test_if_even_condition(void)
{
    static const char *src =
        "\tORG 100H\r\n"
        "\tIF 2\r\n"       /* bit0=0: 2.0 FALSE, 2.1 TRUE */
        "\tDB 0AAH\r\n"
        "\tENDIF\r\n"
        "\tEND\r\n";
    log_t L;

    /* Default (2.0): body skipped, nothing emitted. */
    drasm_asm_result_t r0 = run_opts(src, &L, NULL, NULL);
    CHECK_EQ_INT(L.n, 0);
    CHECK_EQ_INT(r0.errors, 0);

    /* --asm21: body assembled, AA emitted at 0100. */
    drasm_asmopts_t o21 = { .asm21 = 1 };
    drasm_asm_result_t r1 = run_opts(src, &L, NULL, &o21);
    CHECK_EQ_INT(L.n, 1);
    CHECK_EQ_INT(L.byte[0], 0xAA);
    CHECK_EQ_INT(L.addr[0], 0x0100);
    CHECK_EQ_INT(r1.errors, 0);
}

/* ASM 2.0 SET bug vs --asm21 fix: the first SET of N leaves value 0 on the
 * defining pass, so the guarded block is skipped there; on the output pass N is
 * already SET (correct value), the block assembles, and TAG's address disagrees
 * between passes -> a phase error. --asm21 evaluates the first SET correctly, so
 * both passes agree and there is no phase error. Emitted bytes are identical in
 * both modes (the output pass has the correct value either way). */
static void test_set_first_value(void)
{
    static const char *src =
        "\tORG 100H\r\n"
        "N\tSET 1\r\n"
        "\tIF N\r\n"        /* 2.0 defining pass: N=0 -> skip; output pass: N=1 */
        "\tDB 0,0,0\r\n"
        "\tENDIF\r\n"
        "TAG:\tDB 0\r\n"
        "\tEND\r\n";
    /* Emitted bytes are identical in both modes (the output pass has the correct
     * N either way): DB 0,0,0 then TAG's DB 0. The SET bug shows only as the
     * phase error it induces, not in the byte stream. */
    static const uint8_t exp[] = { 0x00, 0x00, 0x00, 0x00 };
    log_t L;

    /* Default (2.0): first SET leaves N=0 on the defining pass, so the block is
     * skipped there but assembled on the output pass -> TAG's address disagrees
     * between passes: a phase error. */
    drasm_asm_result_t r0 = run_opts(src, &L, NULL, NULL);
    check_bytes(&L, exp, sizeof exp);
    CHECK(r0.errors >= 1);

    /* --asm21: N=1 on both passes, TAG is consistent, no phase error. */
    drasm_asmopts_t o21 = { .asm21 = 1 };
    drasm_asm_result_t r1 = run_opts(src, &L, NULL, &o21);
    check_bytes(&L, exp, sizeof exp);
    CHECK_EQ_INT(r1.errors, 0);
}

int main(void)
{
    test_encodings();
    test_labels_forward_ref_org();
    test_data_directives();
    test_conditional_assembly();
    test_undefined_symbol_error();
    test_mnemonic_in_operand();
    test_rst_out_of_range();
    test_if_even_condition();
    test_set_first_value();
    TEST_MAIN_RETURN();
}
