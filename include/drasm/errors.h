/* errors.h — error-flag reference + terminal messages (spec §16, DRI AS1IO).
 *
 * Two distinct error channels, exactly as the original assembler:
 *
 *  1. Per-line error FLAGS — a single character stamped in column 0 of the
 *     listing line. Only the first flag on a physical line sticks (PERR). These
 *     are RAISED inside the assembler/evaluator (assembler.c, expr.c) as they
 *     detect problems; this header just documents the complete set so there is
 *     one authoritative table. See drasm_error_flag_desc().
 *
 *  2. Terminal (fatal) MESSAGES — printed to the console when the assembler
 *     cannot proceed (missing source, table overflow, I/O failure) or completes
 *     normally. Their text is transcribed verbatim from AS1IO/AS3SYM.
 *
 * The listing itself carries no header/footer; the banner, the trailing
 * next-free-address / USE FACTOR / END OF ASSEMBLY lines are CONSOLE output.
 */
#ifndef DRASM_ERRORS_H
#define DRASM_ERRORS_H

#include <stdint.h>
#include <stdio.h>

#include "drasm/symbols.h"

/* The 12 single-character listing flags the source emits (manual documents 8).
 * `flag` is the column-0 character; `desc` is a short human explanation. */
typedef struct {
    char        flag;
    const char *desc;
} drasm_error_flag_t;

/* NULL-terminated table of all 12 flags, in source order (D E L N O P R V C S B U). */
const drasm_error_flag_t *drasm_error_flags(void);

/* Human description for a flag character, or NULL if it is not a known flag. */
const char *drasm_error_flag_desc(char flag);

/* Terminal (fatal) conditions. The message text matches the original exactly. */
typedef enum {
    DRASM_FATAL_NO_SOURCE,     /* NO SOURCE FILE PRESENT      */
    DRASM_FATAL_NO_DIR_SPACE,  /* NO DIRECTORY SPACE          */
    DRASM_FATAL_NAME_ERROR,    /* SOURCE FILE NAME ERROR      */
    DRASM_FATAL_READ_ERROR,    /* SOURCE FILE READ ERROR      */
    DRASM_FATAL_WRITE_ERROR,   /* OUTPUT FILE WRITE ERROR     */
    DRASM_FATAL_CANNOT_CLOSE,  /* CANNOT CLOSE FILES          */
    DRASM_FATAL_SYMTAB_OVERFLOW/* SYMBOL TABLE OVERFLOW       */
} drasm_fatal_t;

/* The exact message string for a fatal condition (no trailing newline). */
const char *drasm_fatal_message(drasm_fatal_t which);

/* Print a fatal message to `out` followed by a newline (mirrors PCON of the
 * DB-CR string). Use for terminal conditions before aborting. */
void drasm_print_fatal(FILE *out, drasm_fatal_t which);

/* Print the end-of-assembly console footer, exactly as the ENDAS routine:
 *   <next-free-addr>            4 hex digits
 *   <nn>H USE FACTOR            symbol-table utilisation, 2 hex digits
 *   END OF ASSEMBLY
 * `next_addr` is FPC after pass 1; `syms` supplies the table geometry. The
 * listing FILE never receives this — it is console only. */
void drasm_print_footer(FILE *out, uint16_t next_addr,
                        const drasm_symtab_t *syms);

/* The USE FACTOR byte the footer prints: (SYTOP-SYBAS)/((SYMAX-SYBAS)/256),
 * saturated to 0xFF. Exposed for testing. See DRASM_SYM_SPAN below. */
uint8_t drasm_use_factor(const drasm_symtab_t *syms);

#endif /* DRASM_ERRORS_H */
