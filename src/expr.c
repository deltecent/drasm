/* expr.c — expression evaluator (spec §13, mirrors DRI AS5OPER). See expr.h. */
#include "drasm/expr.h"

#include <string.h>

#define CH_CR  0x0D
#define CH_LF  0x0A

/* ---- operators -------------------------------------------------------------
 * ids double as VSTACK-applier selectors; priorities are the actual comparison
 * keys (see spec §13). LPAREN is a marker only. */
enum {
    OP_MUL, OP_DIV, OP_MOD, OP_SHL, OP_SHR, /* priority 80 */
    OP_ADD, OP_SUB,                         /* priority 70 (binary) */
    OP_NEG,                                 /* priority 70 (unary -) */
    OP_NOT,                                 /* priority 60 (unary) */
    OP_AND,                                 /* priority 50 */
    OP_OR, OP_XOR,                          /* priority 40 */
    OP_LPAREN                               /* priority 20 (marker) */
};

static int op_priority(int op)
{
    switch (op) {
    case OP_MUL: case OP_DIV: case OP_MOD: case OP_SHL: case OP_SHR: return 80;
    case OP_ADD: case OP_SUB: case OP_NEG:                          return 70;
    case OP_NOT:                                                    return 60;
    case OP_AND:                                                    return 50;
    case OP_OR: case OP_XOR:                                        return 40;
    case OP_LPAREN:                                                 return 20;
    default:                                                        return 0;
    }
}

static int op_is_unary(int op) { return op == OP_NEG || op == OP_NOT; }

/* ---- fixed-depth stacks ----------------------------------------------------
 * The original bounds expression complexity; overflow raises 'O'. */
#define ESTACK_MAX 32

typedef struct {
    uint16_t vstk[ESTACK_MAX];
    int      vtop;
    int      ostk[ESTACK_MAX];
    int      otop;
    char     err; /* first error sticks */
} estate_t;

static void set_err(estate_t *e, char c)
{
    if (e->err == 0)
        e->err = c;
}

static void vpush(estate_t *e, uint16_t v)
{
    if (e->vtop >= ESTACK_MAX) { set_err(e, 'O'); return; }
    e->vstk[e->vtop++] = v;
}

static uint16_t vpop(estate_t *e)
{
    if (e->vtop <= 0) { set_err(e, 'E'); return 0; }
    return e->vstk[--e->vtop];
}

/* Apply a single operator to the value stack. */
static void apply(estate_t *e, int op)
{
    if (op == OP_LPAREN) { /* an unmatched '(' reached the applier */
        set_err(e, 'E');
        return;
    }
    if (op_is_unary(op)) {
        uint16_t a = vpop(e);
        uint16_t r = 0;
        switch (op) {
        case OP_NEG: r = (uint16_t)(0u - a); break;
        case OP_NOT: r = (uint16_t)~a; break;
        }
        vpush(e, r);
        return;
    }

    uint16_t b = vpop(e);
    uint16_t a = vpop(e);
    uint16_t r = 0;
    switch (op) {
    case OP_MUL: r = (uint16_t)(a * b); break;
    case OP_DIV: r = b ? (uint16_t)(a / b) : (set_err(e, 'E'), (uint16_t)0); break;
    case OP_MOD: r = b ? (uint16_t)(a % b) : (set_err(e, 'E'), (uint16_t)0); break;
    case OP_SHL: r = (b >= 16) ? 0 : (uint16_t)(a << b);
                 if (b > 16) set_err(e, 'E');
                 break;
    case OP_SHR: r = (b >= 16) ? 0 : (uint16_t)(a >> b);
                 if (b > 16) set_err(e, 'E');
                 break;
    case OP_ADD: r = (uint16_t)(a + b); break;
    case OP_SUB: r = (uint16_t)(a - b); break;
    case OP_AND: r = (uint16_t)(a & b); break;
    case OP_OR:  r = (uint16_t)(a | b); break;
    case OP_XOR: r = (uint16_t)(a ^ b); break;
    }
    vpush(e, r);
}

/* Pop-and-apply while the operator on top has priority >= `incoming`. Never
 * pops a '(' marker (priority 20 stops it against real operators). */
static void reduce(estate_t *e, int incoming)
{
    while (e->otop > 0 && op_priority(e->ostk[e->otop - 1]) >= incoming)
        apply(e, e->ostk[--e->otop]);
}

static void opush(estate_t *e, int op)
{
    if (e->otop >= ESTACK_MAX) { set_err(e, 'O'); return; }
    e->ostk[e->otop++] = op;
}

/* ---- operand helpers ------------------------------------------------------ */

/* Register / operand reserved words (§3): value substituted directly. */
static int register_value(const char *name, uint16_t *out)
{
    static const struct { const char *n; uint16_t v; } regs[] = {
        {"A", 7}, {"B", 0}, {"C", 1}, {"D", 2}, {"E", 3},
        {"H", 4}, {"L", 5}, {"M", 6}, {"SP", 6}, {"PSW", 6},
    };
    for (unsigned i = 0; i < sizeof(regs) / sizeof(regs[0]); i++)
        if (strcmp(name, regs[i].n) == 0) { *out = regs[i].v; return 1; }
    return 0;
}

/* Operator words (§13): NOT/AND/OR/XOR/MOD/SHL/SHR. Returns op id or -1. */
static int operator_word(const char *name)
{
    if (strcmp(name, "MOD") == 0) return OP_MOD;
    if (strcmp(name, "SHL") == 0) return OP_SHL;
    if (strcmp(name, "SHR") == 0) return OP_SHR;
    if (strcmp(name, "NOT") == 0) return OP_NOT;
    if (strcmp(name, "AND") == 0) return OP_AND;
    if (strcmp(name, "OR")  == 0) return OP_OR;
    if (strcmp(name, "XOR") == 0) return OP_XOR;
    return -1;
}

/* String constant in expression context: 1 char -> low byte; 2 chars ->
 * ('c1'<<8)|'c0', i.e. the FIRST char is the LOW byte, per the source (§13,
 * contradicting the manual). Empty -> 0. Only the first two chars are used.
 * The source stores string bytes verbatim (no parity masking — AS5OPER OP1
 * copies ACCUM straight to the value stack), so we do not mask either. */
static uint16_t string_value(const drasm_token_t *t)
{
    uint16_t v = 0;
    if (t->len >= 1) v = (uint16_t)(t->text[0]);
    if (t->len >= 2) v = (uint16_t)(v | ((uint16_t)t->text[1] << 8));
    return v;
}

static int is_terminator(const drasm_token_t *t)
{
    return t->kind == DTOK_EOF ||
           (t->kind == DTOK_SPECL &&
            (t->ch == ',' || t->ch == CH_CR || t->ch == '!'));
}

static char eval_impl(drasm_scanner_t *s, drasm_symtab_t *syms, uint16_t pc,
                      drasm_word_resolver_t resolve_word, void *ctx,
                      const drasm_token_t *first, drasm_eval_result_t *out)
{
    estate_t e = {0};
    e.err = 0;

    out->value = 0;
    out->err = 0;
    out->terminator = 0;
    out->undefined = 0;
    out->empty = 0;

    int expect_operand = 1; /* start expecting an operand or unary op */
    int have_any = 0;       /* saw at least one meaningful token */

    for (;;) {
        drasm_token_t t;
        if (first) { t = *first; first = NULL; }
        else drasm_scan(s, &t);

        /* forward scanner-level V/O errors */
        if (t.err)
            set_err(&e, t.err);

        /* An LF reached here means a PRIOR operand on this statement already
         * consumed the line's CR (a missing comma / missing operand), so this
         * read has overrun into the next physical line. 2.0 flags 'E', abandons
         * the value (stays 0), and skips the remainder of that next line up to
         * its end-of-statement — which is why the overrun swallows the whole
         * following source line and the emitted code lags onto its listing. */
        if (t.kind == DTOK_SPECL && t.ch == CH_LF) {
            set_err(&e, 'E');
            for (;;) {
                drasm_token_t d;
                drasm_scan(s, &d);
                if (d.kind == DTOK_EOF) { out->terminator = 0; break; }
                if (d.kind == DTOK_SPECL && (d.ch == CH_CR || d.ch == '!')) {
                    out->terminator = d.ch;
                    break;
                }
            }
            break;
        }

        if (is_terminator(&t)) {
            out->terminator = (t.kind == DTOK_EOF) ? 0 : t.ch;
            if (expect_operand && have_any) /* trailing operator with no operand */
                set_err(&e, 'E');
            break;
        }

        if (expect_operand) {
            have_any = 1;
            switch (t.kind) {
            case DTOK_NUMB:
                vpush(&e, t.value);
                expect_operand = 0;
                break;
            case DTOK_STRNG:
                vpush(&e, string_value(&t));
                expect_operand = 0;
                break;
            case DTOK_IDEN: {
                uint16_t rv;
                int opw = operator_word((char *)t.text);
                if (opw == OP_NOT) {          /* unary operator word */
                    opush(&e, OP_NOT);
                    /* still expecting an operand */
                    break;
                } else if (opw >= 0) {         /* binary operator word in operand slot */
                    set_err(&e, 'E');
                    break;
                } else if (register_value((char *)t.text, &rv)) {
                    vpush(&e, rv);
                    expect_operand = 0;
                    break;
                }
                int rc = resolve_word ? resolve_word(ctx, (char *)t.text, &rv) : 0;
                if (rc == 1) {                 /* mnemonic -> opcode byte */
                    vpush(&e, rv);
                    expect_operand = 0;
                } else if (rc == 2) {          /* pseudo-op illegal in expression */
                    set_err(&e, 'E');
                    vpush(&e, 0);
                    expect_operand = 0;
                } else {                       /* symbol reference (§13, OP7) */
                    drasm_symbol_t *sym = drasm_sym_find(syms, (char *)t.text);
                    if (!sym) {                /* first sighting -> enter, phase 'P' */
                        set_err(&e, 'P');
                        out->undefined = 1;
                        sym = drasm_sym_intern(syms, (char *)t.text);
                        if (!sym) set_err(&e, 'O');
                        vpush(&e, sym ? sym->value : 0);
                    } else if ((sym->type & 0x7) == 0) { /* known but undefined -> 'U' */
                        set_err(&e, 'U');
                        out->undefined = 1;
                        vpush(&e, sym->value);
                    } else {
                        vpush(&e, sym->value);
                    }
                    expect_operand = 0;
                }
                break;
            }
            case DTOK_SPECL:
                switch (t.ch) {
                case '(':
                    opush(&e, OP_LPAREN);
                    break;
                case '+': /* unary plus: no-op */
                    break;
                case '-':
                    opush(&e, OP_NEG);
                    break;
                case '$':
                    vpush(&e, pc);
                    expect_operand = 0;
                    break;
                default:
                    set_err(&e, 'E');
                    break;
                }
                break;
            default:
                set_err(&e, 'E');
                break;
            }
        } else { /* expecting a binary operator or ')' */
            int op = -1;
            if (t.kind == DTOK_IDEN) {
                op = operator_word((char *)t.text);
                if (op == OP_NOT) op = -1; /* NOT is not binary */
            } else if (t.kind == DTOK_SPECL) {
                switch (t.ch) {
                case '*': op = OP_MUL; break;
                case '/': op = OP_DIV; break;
                case '+': op = OP_ADD; break;
                case '-': op = OP_SUB; break;
                case ')':
                    /* pop-and-apply back to the matching '(' */
                    while (e.otop > 0 && e.ostk[e.otop - 1] != OP_LPAREN)
                        apply(&e, e.ostk[--e.otop]);
                    if (e.otop > 0 && e.ostk[e.otop - 1] == OP_LPAREN)
                        e.otop--; /* discard '(' */
                    else
                        set_err(&e, 'E'); /* unbalanced ')' */
                    continue;
                default: break;
                }
            }
            if (op < 0) { /* two operands in a row / stray token */
                set_err(&e, 'E');
                continue;
            }
            reduce(&e, op_priority(op));
            opush(&e, op);
            expect_operand = 1;
        }
    }

    if (!have_any) {
        out->empty = 1;
    } else {
        /* flush remaining operators; a surviving '(' marker is unbalanced */
        while (e.otop > 0) {
            int op = e.ostk[--e.otop];
            if (op == OP_LPAREN)
                set_err(&e, 'E');
            else
                apply(&e, op);
        }
        if (e.vtop == 1)
            out->value = e.vstk[0];
        else
            set_err(&e, 'E'); /* leftover/missing operands */
    }

    out->err = e.err;
    return out->err;
}

char drasm_eval(drasm_scanner_t *s, drasm_symtab_t *syms, uint16_t pc,
                drasm_word_resolver_t resolve_word, void *ctx,
                drasm_eval_result_t *out)
{
    return eval_impl(s, syms, pc, resolve_word, ctx, NULL, out);
}

char drasm_eval_prefetched(drasm_scanner_t *s, drasm_symtab_t *syms, uint16_t pc,
                           drasm_word_resolver_t resolve_word, void *ctx,
                           const drasm_token_t *first, drasm_eval_result_t *out)
{
    return eval_impl(s, syms, pc, resolve_word, ctx, first, out);
}
