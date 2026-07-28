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
 * as syms->bytes. (SYMAX-SYBAS) is the table's total span, where
 * SYBAS = ENDA = end of the assembler image (20F0H, a build constant) and
 * SYMAX = [0006H] = the BDOS entry pointer CP/M planted at cold boot.
 *
 * SYMAX is therefore a property of the HOST'S RAM SIZE, nothing else: it is the
 * top of the transient program area, which moves with the CP/M memory map. On a
 * real 56K altairsim disk it is 0BF06H, giving a span of 9E16H and a divisor of
 * 9EH (158) — but change the machine to 48K or 64K and the genuine ASM prints a
 * different number for the SAME source. There is no such thing as "the" span.
 *
 * A modern host has no CP/M memory map, no BDOS pointer, and no fixed TPA top,
 * so this metric has no meaning here. We deliberately report 000H rather than
 * pin the output to one arbitrary machine size. This is a DECISION, not a stub:
 * do not "fix" it by hardcoding a 56K span — that would only make ASM match one
 * disk and mismatch every other. USE FACTOR is console-only (never any
 * byte-tested file), so 000H affects nothing but the informational footer. */
#define DRASM_SYM_SPAN 0 /* intentional: host-RAM metric is meaningless here */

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

/* --- LOAD utility messages (DRI LOAD.PLM, verbatim) ---------------------- */

static const char *const LOAD_MSG[] = {
    [DRASM_LOAD_MSG_CANNOT_OPEN]  = "CANNOT OPEN SOURCE",
    [DRASM_LOAD_MSG_NO_DIR_SPACE] = "NO MORE DIRECTORY SPACE",
    [DRASM_LOAD_MSG_CANNOT_CLOSE] = "CANNOT CLOSE FILE",
    [DRASM_LOAD_MSG_INVERTED]     = "INVERTED LOAD ADDRESS",
    [DRASM_LOAD_MSG_DISK_WRITE]   = "DISK WRITE",
    [DRASM_LOAD_MSG_DISK_READ]    = "DISK READ",
    [DRASM_LOAD_MSG_INVALID_HEX]  = "INVALID HEX DIGIT",
    [DRASM_LOAD_MSG_CHECKSUM]     = "CHECK SUM ERROR ", /* trailing space is DRI's */
};

const char *drasm_load_message(drasm_load_msg_t which)
{
    return LOAD_MSG[which];
}

void drasm_load_print_error(FILE *out, drasm_load_msg_t which,
                            uint16_t load_addr)
{
    /* PERROR: "ERROR: <msg>, LOAD ADDRESS <hhhh>" (PRINT prepends CRLF on CP/M;
     * on a modern console we drop the leading blank line). */
    fprintf(out, "ERROR: %s, LOAD ADDRESS %04X\n", LOAD_MSG[which], load_addr);
}

void drasm_load_print_diagnose(FILE *out, drasm_load_msg_t which,
                               uint16_t load_addr, uint16_t err_addr,
                               const uint8_t *image)
{
    /* DIAGNOSE: message, then the two addresses, then a hex dump of the bytes
     * accepted for the failing record. Addresses are 4 hex, bytes 2 hex, 16 to
     * a line each prefixed by its address (LOAD's NEWLINE). */
    fprintf(out, "%s\n", LOAD_MSG[which]);
    fprintf(out, "LOAD  ADDRESS %04X\n", load_addr);
    fprintf(out, "ERROR ADDRESS %04X\n", err_addr);
    fprintf(out, "BYTES READ:\n");
    for (uint16_t a = load_addr; a < err_addr; a++) {
        if (a == load_addr || (a & 0x0F) == 0)
            fprintf(out, "%s%04X: ", (a == load_addr) ? "" : "\n", a);
        fprintf(out, "%02X ", image[a]);
    }
    fprintf(out, "\n");
}
