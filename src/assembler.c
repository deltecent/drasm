/* assembler.c — two-pass driver + code generation (spec §12/§14, AS6MAIN).
 *
 * Mirrors the AS6MAIN main loop and its directive/opcode handlers. The register
 * masking, base-byte arithmetic and error flags are transcribed from the Sxxx
 * handlers; operand values come from the shared evaluator (expr.c). Bytes are
 * pushed to the caller's emit callback during pass 1 only, matching FILHB's
 * "emit at FPC then advance" and "skip output on pass 0" behavior.
 */
#include "drasm/assembler.h"

#include <string.h>

#include "drasm/expr.h"
#include "drasm/opcodes.h"
#include "drasm/scanner.h"

#define CH_CR 0x0D
#define CH_LF 0x0A

typedef struct {
    drasm_scanner_t scan;
    drasm_symtab_t *syms;

    uint16_t aspc; /* ASPC — pseudo program counter (current line address) */
    uint16_t fpc;  /* FPC  — fill address for the next emitted byte */
    uint16_t epc;  /* EPC  — END start address (default 0) */
    int      pass; /* 0 = defining pass, 1 = output pass */
    int      ended;/* END directive (or IF/EOF terminal) seen */

    drasm_emit_fn emit;
    void         *emit_ctx;

    drasm_listwriter_t *lw;         /* .PRN listing sink (NULL if none) */
    size_t              line_start; /* src offset of the current physical line */

    drasm_symbol_t *sylab; /* pending label for the current statement (SYLAB) */

    /* one-token pushback for the label/':' lookahead */
    int            have_pending;
    drasm_token_t  pending;

    /* per-operand / per-line bookkeeping */
    unsigned char term;   /* terminator char that ended the last operand */
    int           empty;  /* last operand was empty */
    char          operr;  /* error flag from the last operand eval */
    char          line_err;/* first error on the current physical line (sticks) */

    unsigned errors;   /* count of erroneous lines on pass 1 */
    int      overflow; /* symbol-table overflow (fatal) */
    int      asm21;    /* --asm21: apply the ASM 2.1 IF/SET bug fixes */
} asmst;

/* Record an error flag: only the first per physical line sticks (PERR), and we
 * count one erroneous line per line on the output pass. */
static void perr(asmst *A, char c)
{
    if (A->line_err == 0) {
        A->line_err = c;
        if (A->pass == 1)
            A->errors++;
    }
}

/* ---- listing (.PRN) ------------------------------------------------------- */

/* PADD: print an address field explicitly (ORG/DS/END). Pass 1 + listing only. */
static void list_addr(asmst *A, uint16_t v)
{
    if (A->pass == 1 && A->lw)
        drasm_list_addr(A->lw, v);
}

/* SEQU listing: computed value in the address field followed by '='. */
static void list_equ(asmst *A, uint16_t v)
{
    if (A->pass == 1 && A->lw)
        drasm_list_equ(A->lw, v);
}

/* Flush one listing line covering src[line_start, lf_pos); echo drops CR/LF and
 * truncates at 104 chars (PBMAX-NBMAX). Advances line_start to `next`. */
static void list_line(asmst *A, size_t lf_pos, size_t next)
{
    if (A->pass == 1 && A->lw) {
        char echo[104];
        size_t n = 0;
        const unsigned char *s = A->scan.src;
        for (size_t i = A->line_start; i < lf_pos && n < sizeof echo; i++) {
            unsigned char c = s[i];
            if (c == CH_CR || c == CH_LF)
                continue; /* GNC never echoes CR/LF */
            echo[n++] = (char)c;
        }
        drasm_list_flush(A->lw, A->line_err ? A->line_err : ' ', echo, n);
    }
    A->line_start = next;
    A->line_err = 0;
}

/* Scanner LF hook: flush the current listing line the instant an LF is
 * consumed — by the main loop OR by an evaluator reading past its own line.
 * This is the char-level QBUFF flush that decouples the source echo (per
 * physical line) from code emission (per statement). */
static void on_lf_cb(void *ctx, size_t lf_pos)
{
    asmst *A = (asmst *)ctx;
    list_line(A, lf_pos, lf_pos + 1);
}

/* ---- byte emission / location counter ------------------------------------- */

static void emit_byte(asmst *A, uint8_t b)
{
    if (A->pass == 1) {
        if (A->emit)
            A->emit(A->emit_ctx, A->fpc, b);
        if (A->lw)
            drasm_list_code(A->lw, A->aspc, b); /* FILHB print step */
    }
    A->fpc = (uint16_t)(A->fpc + 1);
}

static void set_aspc(asmst *A) { A->aspc = A->fpc; } /* SETAS: ASPC = FPC */

/* Scan the next token. The listing flush is driven by the scanner's LF hook
 * (on_lf_cb), so LFs consumed here OR inside the expression evaluator flush the
 * pending line uniformly — that is what makes read-ahead code lag by a line. */
static drasm_tokkind_t a_scan(asmst *A, drasm_token_t *t)
{
    return drasm_scan(&A->scan, t);
}

/* FILAB: assign the pending label. Pass 0 defines it (dup -> 'L'); pass 1
 * verifies the value against ASPC (mismatch / still-undefined -> 'P'). */
static void fill_label(asmst *A)
{
    drasm_symbol_t *s = A->sylab;
    if (!s)
        return;
    A->sylab = NULL;
    if (A->pass == 0) {
        /* Labels are last-writer-wins: a redefinition silently overwrites and
         * is NOT flagged 'L' (verified against 2.0 — see tests/golden/DUPLBL).
         * The resulting value mismatch surfaces as a phase error on pass 1. */
        s->type = DSYM_PLABEL;
        s->value = A->aspc;
        s->defined_pass = 0;
    } else {
        if ((s->type & 0x7) == 0)
            perr(A, 'P'); /* never defined */
        else if (s->value != A->aspc)
            perr(A, 'P'); /* phase error against the final (last-wins) value */
    }
}

/* INCPC: fill any label at the instruction address, then ASPC = FPC. */
static void end_insn(asmst *A)
{
    fill_label(A);
    set_aspc(A);
}

/* ---- operand evaluation --------------------------------------------------- */

static uint16_t oper(asmst *A)
{
    drasm_eval_result_t r;
    drasm_eval(&A->scan, A->syms, A->aspc, drasm_resolve_reserved, A, &r);
    if (r.err)
        perr(A, r.err);
    A->term = r.terminator;
    A->empty = r.empty;
    A->operr = r.err;
    return r.value;
}

static uint16_t oper_prefetched(asmst *A, const drasm_token_t *first)
{
    drasm_eval_result_t r;
    drasm_eval_prefetched(&A->scan, A->syms, A->aspc, drasm_resolve_reserved, A,
                          first, &r);
    if (r.err)
        perr(A, r.err);
    A->term = r.terminator;
    A->empty = r.empty;
    A->operr = r.err;
    return r.value;
}

/* EXP8: 16-bit operand whose high byte must be zero (else 'V'). */
static uint8_t exp8(asmst *A)
{
    uint16_t v = oper(A);
    if (v >> 8)
        perr(A, 'V');
    return (uint8_t)v;
}

/* EXP3: EXP8 then require 0..7 (else 'V', masked to 3 bits). */
static uint8_t exp3(asmst *A)
{
    uint8_t b = exp8(A);
    if (b >= 8) {
        perr(A, 'V');
        b &= 7;
    }
    return b;
}

/* SHREG: EXP3 shifted left by 3 (register in bits 5-3). */
static uint8_t shreg(asmst *A) { return (uint8_t)((exp3(A) << 3) & 0x38); }

/* CHCOM: the previous operand must have been comma-terminated (else 'C'). */
static void chcom(asmst *A)
{
    if (A->term != ',')
        perr(A, 'C');
}

/* ---- instruction categories (O1..O15) ------------------------------------- */

static void emit_addr(asmst *A, uint16_t v)
{
    emit_byte(A, (uint8_t)v);          /* low byte first (little-endian) */
    emit_byte(A, (uint8_t)(v >> 8));   /* then high byte */
}

static void dispatch_insn(asmst *A, const drasm_rwinfo_t *info)
{
    uint8_t base = info->value;
    switch (info->cat) {
    case OC_SIMPLE:
        emit_byte(A, base);
        break;
    case OC_LXI: { /* rp{B,D,H,SP} + 2-byte addr */
        uint8_t rc = shreg(A);
        if (rc & 0x08) perr(A, 'R');
        emit_byte(A, (uint8_t)(base | (rc & 0x30)));
        chcom(A);
        emit_addr(A, oper(A));
        break;
    }
    case OC_DAD: {
        uint8_t rc = shreg(A);
        if (rc & 0x08) perr(A, 'R');
        emit_byte(A, (uint8_t)(base | (rc & 0x30)));
        break;
    }
    case OC_PUSH: { /* rp{B,D,H,PSW}; A(=7) tolerated as PSW slot */
        uint8_t rc = shreg(A);
        if (rc != 0x38 && (rc & 0x08)) perr(A, 'R');
        emit_byte(A, (uint8_t)(base | (rc & 0x30)));
        break;
    }
    case OC_JMP: /* JMP/CALL/Jcc/Ccc: opcode + 2-byte addr */
        emit_byte(A, base);
        emit_addr(A, oper(A));
        break;
    case OC_MOV: { /* r,r — MOV M,M yields 76H (HLT), as the source does */
        uint8_t op = (uint8_t)(base | shreg(A));
        chcom(A);
        op = (uint8_t)(op | exp3(A));
        emit_byte(A, op);
        break;
    }
    case OC_MVI: /* r,e8 */
        emit_byte(A, (uint8_t)(base | shreg(A)));
        chcom(A);
        emit_byte(A, exp8(A));
        break;
    case OC_ACCI: /* acc immediate e8 */
        emit_byte(A, base);
        emit_byte(A, exp8(A));
        break;
    case OC_LDAX: { /* rp{B,D} */
        uint8_t rc = shreg(A);
        if (rc & 0x28) perr(A, 'R');
        emit_byte(A, (uint8_t)(base | (rc & 0x10)));
        break;
    }
    case OC_LHLD: /* LHLD/SHLD/LDA/STA e16 */
        emit_byte(A, base);
        emit_addr(A, oper(A));
        break;
    case OC_ACCR: /* acc-register ALU, r 0..7 */
        emit_byte(A, (uint8_t)(base | exp3(A)));
        break;
    case OC_INR: /* INR/DCR r 0..7 in bits 5-3 */
        emit_byte(A, (uint8_t)(base | shreg(A)));
        break;
    case OC_INX: { /* rp{B,D,H,SP} */
        uint8_t rc = shreg(A);
        if (rc & 0x08) perr(A, 'R');
        emit_byte(A, (uint8_t)(base | (rc & 0x30)));
        break;
    }
    case OC_RST: { /* n 0..7 in bits 5-3 */
        uint8_t n = exp8(A);
        if (n >= 8) {
            /* Out-of-range RST: 2.0 flags V and emits an error-path artifact
             * byte rather than C7|((n&7)<<3). The genuine ASM.COM byte is a
             * MOV r,M-shaped value 56/5E/76/7E depending only on bits 0 and 2
             * of n (derived from golden RSTPROBE across n=8..17). We reproduce
             * it exactly for byte-for-byte fidelity; no well-formed program
             * reaches this branch. See tests/golden/cases/RSTPROBE.asm. */
            perr(A, 'V');
            emit_byte(A, (uint8_t)(0x56 | ((n & 1) << 3) | ((n & 4) << 3)));
        } else {
            emit_byte(A, (uint8_t)(base | (uint8_t)(n << 3)));
        }
        break;
    }
    case OC_IN: /* IN/OUT e8 */
        emit_byte(A, base);
        emit_byte(A, exp8(A));
        break;
    default:
        perr(A, 'S');
        break;
    }
    end_insn(A);
}

/* ---- pseudo-ops ----------------------------------------------------------- */

static void skip_to_eol(asmst *A)
{
    for (;;) {
        drasm_token_t t;
        a_scan(A, &t);
        if (t.kind == DTOK_EOF)
            return; /* the main loop re-reads EOF and ends the pass */
        if (t.kind == DTOK_SPECL && (t.ch == CH_CR || t.ch == '!'))
            return;
    }
}

static void do_db(asmst *A)
{
    fill_label(A); /* SDB: label = current ASPC */
    for (;;) {
        drasm_token_t t;
        a_scan(A, &t);
        if (t.kind == DTOK_STRNG && t.len != 1) {
            /* long string (length 0,2,3,...): emit bytes verbatim */
            for (unsigned i = 0; i < t.len; i++)
                emit_byte(A, t.text[i]);
            set_aspc(A);
            drasm_token_t d;
            a_scan(A, &d); /* the delimiter after the string */
            if (d.kind == DTOK_SPECL)
                A->term = d.ch;
            else {
                perr(A, 'D');
                A->term = 0;
            }
        } else {
            /* expression item (number, symbol, 1-char string, ...) */
            uint16_t v = oper_prefetched(A, &t);
            if (v >> 8) {
                /* Value does not fit 8 bits: 2.0 flags 'D' and emits a FIXED
                 * artifact byte 0CH (constant across the operand value — the
                 * low byte of the same 010CH internal constant the EQU-redef
                 * path prints), NOT the low byte of the operand. Verified on
                 * real ASM.COM across 100H..0FFFFH. */
                perr(A, 'D');
                emit_byte(A, 0x0C);
            } else {
                emit_byte(A, (uint8_t)v);
            }
            set_aspc(A);
        }
        if (A->term == ',')
            continue;
        break;
    }
}

static void do_dw(asmst *A)
{
    fill_label(A);
    for (;;) {
        emit_addr(A, oper(A)); /* little-endian 16-bit */
        set_aspc(A);
        if (A->term == ',')
            continue;
        break;
    }
}

static void do_ds(asmst *A)
{
    fill_label(A);            /* label = current ASPC (before reservation) */
    list_addr(A, A->aspc);    /* SDS: PADD before the operand is read */
    uint16_t v = oper(A);
    A->aspc = (uint16_t)(A->aspc + v);
    A->fpc = A->aspc;         /* resume past the reserved area; no bytes emitted */
}

static void do_org(asmst *A)
{
    uint16_t v = oper(A);
    if (!A->operr) {          /* SORG skips the PC change on an expression error */
        A->aspc = v;
        A->fpc = v;
        list_addr(A, v);      /* PADD: new origin (only when no error) */
    }
    fill_label(A);            /* label = new origin */
}

static void do_equ(asmst *A)
{
    if (!A->sylab) {          /* EQU requires a label */
        perr(A, 'S');
        (void)oper(A);
        return;
    }
    drasm_symbol_t *s = A->sylab; /* capture before fill_label clears it */
    uint16_t save = A->aspc;
    uint16_t v = oper(A);
    A->aspc = v;
    /* A phase-errored EQU (redefining an already-defined symbol so this line's
     * value disagrees with the final last-wins value) prints a FIXED constant
     * 010CH in the address field rather than the computed value — a genuine 2.0
     * artifact, constant across ORG and operand value (golden EQUREDEF). The
     * non-phase (final) definition still prints its real value. */
    int phase = (A->pass == 1 &&
                 ((s->type & 0x7) == 0 || s->value != v));
    fill_label(A);            /* define label = value (may flag 'P') */
    list_equ(A, phase ? 0x010C : v); /* PADDR(value) + '=' at col 6 */
    A->aspc = save;
}

static void do_set(asmst *A)
{
    if (!A->sylab) {
        perr(A, 'S');
        (void)oper(A);
        return;
    }
    drasm_symbol_t *s = A->sylab;
    /* A SET label must be undefined or already a SET (else 'L'). NOTE: the 1.4
     * source L-errors even a first SET of an undefined symbol; we take the
     * sensible reading (undefined -> SET is fine) pending 2.0 golden checks. */
    if ((s->type & 0x7) != 0 && s->type != DSYM_SET)
        perr(A, 'L');
    /* ASM 2.0 SET bug (Mike Douglas 2.1 patch 1DB2h C4->3A): the very first SET
     * of a symbol leaves its value 0, because the "already a SET?" type compare
     * fails while the type is still undefined and the value-expression path is
     * bypassed. The table persists across passes, so on the output pass the type
     * is already SET and the value is assigned correctly — matching Mike's "all
     * subsequent encounters assign the proper value" and yielding phase errors.
     * --asm21 restores full evaluation on the first SET. */
    int first_set = (s->type != DSYM_SET);
    uint16_t v = oper(A);
    s->type = DSYM_SET;
    s->value = (A->asm21 || !first_set) ? v : 0;
    s->defined_pass = A->pass;
    A->sylab = NULL;
}

static void skip_to_endif(asmst *A)
{
    for (;;) {
        drasm_token_t t;
        a_scan(A, &t);
        if (t.kind == DTOK_EOF) {
            perr(A, 'B'); /* IF reached EOF without ENDIF */
            A->ended = 1;
            return;
        }
        if (t.kind == DTOK_IDEN) {
            drasm_rwinfo_t info;
            if (drasm_reserved_lookup((char *)t.text, &info) &&
                info.type == DRW_PSEUDO && info.value == PT_ENDIF)
                return; /* ENDIF found — resume normal assembly */
        }
    }
}

static void do_if(asmst *A)
{
    fill_label(A);
    uint16_t v = oper(A);
    if (A->operr)
        return; /* expression error -> assemble the body (as the source does) */
    /* ASM 2.0 IF bug (Mike Douglas 2.1 patch 1D4Fh RAR/JC -> ORA H/JNZ): 2.0
     * tests only bit 0 of the expression, ignoring the upper 15 bits; --asm21
     * does a full 16-bit nonzero test as the manual describes. */
    if (A->asm21 ? (v != 0) : (v & 1))
        return; /* condition true -> assemble the body */
    skip_to_endif(A);
}

static void do_end(asmst *A)
{
    fill_label(A);
    list_addr(A, A->aspc); /* SEND: PADD current location */
    uint16_t v = oper(A);  /* optional start-address expression */
    if (!A->empty && !A->operr)
        A->epc = v;
    A->ended = 1;

    /* The run loop returns before this line's LF is read, so flush it now:
     * the END line is the last listed line (anything after END is dropped). */
    if (A->pass == 1 && A->lw) {
        size_t p = A->line_start;
        while (p < A->scan.len && A->scan.src[p] != CH_LF)
            p++;
        list_line(A, p, (p < A->scan.len) ? p + 1 : p);
    }
}

static void dispatch_pseudo(asmst *A, const drasm_rwinfo_t *info)
{
    switch (info->value) {
    case PT_DB:    do_db(A); break;
    case PT_DW:    do_dw(A); break;
    case PT_DS:    do_ds(A); break;
    case PT_ORG:   do_org(A); break;
    case PT_EQU:   do_equ(A); break;
    case PT_SET:   do_set(A); break;
    case PT_IF:    do_if(A); break;
    case PT_ENDIF: fill_label(A); break; /* stray ENDIF: harmless no-op */
    case PT_END:   do_end(A); break;
    case PT_MACRO:
    case PT_ENDM:
    case PT_TITLE:
        perr(A, 'N'); /* recognized but not implemented (matches VER 1.4) */
        fill_label(A);
        break;
    default:
        perr(A, 'S');
        break;
    }
}

/* ---- statement loop ------------------------------------------------------- */

static void scan_tok(asmst *A, drasm_token_t *t)
{
    if (A->have_pending) {
        *t = A->pending;
        A->have_pending = 0;
    } else {
        a_scan(A, t);
    }
}

static void run_pass(asmst *A)
{
    A->have_pending = 0;
    A->sylab = NULL;
    A->ended = 0;
    A->line_err = 0;

    for (;;) {
        drasm_token_t t;
        scan_tok(A, &t);

        if (t.kind == DTOK_EOF)
            return; /* physical end -> end of this pass */

        if (t.kind == DTOK_NUMB)
            continue; /* leading line number from an editor -> ignored */

        if (t.kind == DTOK_SPECL) {
            if (t.ch == CH_CR || t.ch == '!') {
                fill_label(A); /* label-only statement */
                continue;
            }
            if (t.ch == CH_LF) {
                fill_label(A);
                A->line_err = 0; /* new physical line: error flag resets */
                continue;
            }
            perr(A, 'S');
            skip_to_eol(A);
            continue;
        }

        if (t.kind == DTOK_STRNG) {
            perr(A, 'S');
            skip_to_eol(A);
            continue;
        }

        /* identifier: an operation (reserved) or a label */
        drasm_rwinfo_t info;
        if (drasm_reserved_lookup((char *)t.text, &info)) {
            if (info.type == DRW_PSEUDO)
                dispatch_pseudo(A, &info);
            else if (info.type == DRW_INSN)
                dispatch_insn(A, &info);
            else {
                perr(A, 'S'); /* register / operator word used as an operation */
                skip_to_eol(A);
            }
            if (A->ended)
                return;
            continue;
        }

        /* a label: enter it, then look for an optional ':' */
        if (A->sylab)
            perr(A, 'L'); /* more than one label on this statement */
        drasm_symbol_t *sym = drasm_sym_intern(A->syms, (char *)t.text);
        if (!sym) {
            A->overflow = 1;
            return;
        }
        A->sylab = sym;

        drasm_token_t t2;
        a_scan(A, &t2);
        if (t2.kind == DTOK_SPECL && t2.ch == ':') {
            /* consume the ':' */
        } else {
            A->pending = t2; /* push back the operation token */
            A->have_pending = 1;
        }
    }
}

int drasm_assemble(const void *src, size_t len,
                   drasm_emit_fn emit, void *emit_ctx,
                   drasm_listwriter_t *lw,
                   drasm_symtab_t *syms,
                   drasm_asm_result_t *result,
                   const drasm_asmopts_t *opts)
{
    asmst A;
    memset(&A, 0, sizeof A);
    A.asm21 = (opts && opts->asm21);

    drasm_symtab_t local;
    int owns = 0;
    if (syms) {
        A.syms = syms;
    } else {
        drasm_symtab_init(&local);
        A.syms = &local;
        owns = 1;
    }
    A.emit = emit;
    A.emit_ctx = emit_ctx;
    A.lw = lw;

    for (int pass = 0; pass < 2; pass++) {
        A.pass = pass;
        drasm_scanner_init(&A.scan, src, len);
        if (pass == 1 && lw) { /* listing pass: enable the char-level LF flush */
            A.scan.on_lf = on_lf_cb;
            A.scan.lf_ctx = &A;
        }
        A.aspc = A.fpc = A.epc = 0;
        A.line_start = 0;
        run_pass(&A);
        if (A.overflow)
            break;
    }

    if (result) {
        result->errors = A.errors;
        result->start_addr = A.epc;
        result->next_addr = A.fpc;
        result->overflow = A.overflow;
    }
    if (A.syms->overflow)
        A.overflow = 1;
    if (owns)
        drasm_symtab_free(&local);
    return A.overflow ? 1 : 0;
}
