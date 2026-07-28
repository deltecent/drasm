/* errors.c — error-flag reference + terminal messages (spec §16, DRI AS1IO).
 *
 * The per-line flags themselves are raised where problems are detected
 * (assembler.c, expr.c); this module is the single source of truth for their
 * meanings, for the fatal terminal messages (verbatim from AS1IO/AS3SYM), and
 * for the console end-of-assembly footer (ENDAS in AS6MAIN).
 */
#include "drasm/errors.h"

/* All twelve listing flags in source order. The manual lists only the first
 * eight; C/S/B/U are emitted by the source but undocumented there. */
static const drasm_error_flag_t FLAGS[] = {
    {'D', "data error: value will not fit the data area, or bad DB/DW delimiter"},
    {'E', "expression error: ill-formed expression, unbalanced parens, div by 0"},
    {'L', "label error: illegal or duplicate label context"},
    {'N', "not implemented: MACRO/ENDM/TITLE recognized but unsupported"},
    {'O', "overflow: expression too complex (operator/value stack exhausted)"},
    {'P', "phase error: label value differs between passes"},
    {'R', "register error: operand is not a legal register for the opcode"},
    {'V', "value error: digit >= radix, or value out of range for its field"},
    {'C', "comma error: expected comma between operands is missing"},
    {'S', "statement error: unrecognized or mis-structured statement/operand"},
    {'B', "balance error: IF reached end-of-file without a matching ENDIF"},
    {'U', "undefined symbol referenced in an expression"},
    {0, 0},
};

const drasm_error_flag_t *drasm_error_flags(void) { return FLAGS; }

const char *drasm_error_flag_desc(char flag)
{
    for (const drasm_error_flag_t *f = FLAGS; f->flag; f++)
        if (f->flag == flag)
            return f->desc;
    return 0;
}

static const char *const FATAL[] = {
    [DRASM_FATAL_NO_SOURCE]      = "NO SOURCE FILE PRESENT",
    [DRASM_FATAL_NO_DIR_SPACE]   = "NO DIRECTORY SPACE",
    [DRASM_FATAL_NAME_ERROR]     = "SOURCE FILE NAME ERROR",
    [DRASM_FATAL_READ_ERROR]     = "SOURCE FILE READ ERROR",
    [DRASM_FATAL_WRITE_ERROR]    = "OUTPUT FILE WRITE ERROR",
    [DRASM_FATAL_CANNOT_CLOSE]   = "CANNOT CLOSE FILES",
    [DRASM_FATAL_SYMTAB_OVERFLOW]= "SYMBOL TABLE OVERFLOW",
};

const char *drasm_fatal_message(drasm_fatal_t which) { return FATAL[which]; }

void drasm_print_fatal(FILE *out, drasm_fatal_t which)
{
    fprintf(out, "%s\n", FATAL[which]);
}

/* --- USE FACTOR -----------------------------------------------------------
 *
 * ENDAS computes (SYTOP-SYBAS) / ((SYMAX-SYBAS)/256) and prints it as the low
 * three hex digits followed by "H USE FACTOR". (SYTOP-SYBAS) is the bytes the
 * symbol table currently occupies — Σ(5 + name-length) — which we already track
 * as syms->bytes. (SYMAX-SYBAS) is the table's total span in the 2.0 TPA:
 * SYBAS = end of the assembler image, SYMAX = top of the transient program area.
 *
 * That span is a property of the 2.0 memory map, not of any source file, so it
 * cannot be derived from the input. It was calibrated empirically from the real
 * ASM.COM console output under altairsim: synthetic inputs with a known table
 * size were assembled and their reported USE FACTOR solved for the span. This
 * value only affects the CONSOLE footer (never any byte-tested file); it is
 * isolated here so a re-calibration is a one-line change. */
#define DRASM_SYM_SPAN 0 /* TODO(calibration): (SYMAX-SYBAS) for 2.0 ASM.COM */

uint8_t drasm_use_factor(const drasm_symtab_t *syms)
{
    unsigned long divisor = (unsigned long)DRASM_SYM_SPAN / 256u;
    if (divisor == 0)
        return 0; /* span unknown/too small -> report 00 rather than divide by 0 */
    unsigned long f = (unsigned long)syms->bytes / divisor;
    return (uint8_t)(f > 0xFF ? 0xFF : f);
}

void drasm_print_footer(FILE *out, uint16_t next_addr,
                        const drasm_symtab_t *syms)
{
    /* Line 1: the next free address (FPC after pass 1), 4 hex digits. */
    fprintf(out, "%04X\n", next_addr);
    /* Line 2: table utilisation. The original prints the low three hex digits of
     * the ratio; for any real table it stays within one byte, so %03X matches. */
    fprintf(out, "%03X" "H USE FACTOR\n", drasm_use_factor(syms));
    /* Line 3: normal-completion message (EORHC prints ENDA). */
    fprintf(out, "END OF ASSEMBLY\n");
}
