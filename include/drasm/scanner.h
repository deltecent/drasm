/* scanner.h — token scanner for drasm (spec §11, mirrors DRI AS2SCAN).
 *
 * Faithful reimplementation of the original ASM scanner. The token stream and
 * classification exactly match AS2SCAN so downstream passes (and byte-exact
 * PRN/HEX output) can be reproduced:
 *
 *   - Every non-string char is folded to upper case on input.
 *   - '$' embedded in an identifier or number is silently dropped.
 *   - Token kind is decided by the first char: letter -> IDEN, digit -> NUMB,
 *     apostrophe -> STRNG, anything else -> SPECL (one char).
 *   - CR, LF and '!' are returned as SPECL tokens carrying their char (the
 *     parser interprets CR/'!' as end-of-statement and LF as a print-buffer
 *     flush, exactly as the original does). 0x1A or physical end -> DTOK_EOF.
 *   - Blanks between tokens are TAB, space and NUL.
 *   - Comments: ';' to end of line, and '*' when it is the first non-blank
 *     char of a line (i.e. the last significant char was LF).
 *   - Numbers: accumulate hex digits, then pick radix from a trailing H/O/Q
 *     lookahead, or a trailing B/D on the last accumulated char, else decimal.
 *     A digit >= radix raises 'V'; the value is still computed mod 65536.
 *   - Strings: '' collapses to a single ', an unterminated string at CR raises
 *     'O', and accumulator overflow past ACMAX also raises 'O'.
 */
#ifndef DRASM_SCANNER_H
#define DRASM_SCANNER_H

#include <stddef.h>
#include <stdint.h>

#define DRASM_ACMAX 64 /* accumulator length (ACMAX) */

typedef enum {
    DTOK_EOF = 0,   /* 0x1A or physical end of source */
    DTOK_IDEN = 1,  /* identifier: text[]/len, folded upper case, '$' removed */
    DTOK_NUMB = 2,  /* number: value holds the 16-bit result (mod 65536) */
    DTOK_STRNG = 3, /* string: text[]/len raw bytes, '' collapsed, no folding */
    DTOK_SPECL = 4  /* single special char in `ch` (incl. CR, LF, '!') */
} drasm_tokkind_t;

typedef struct {
    drasm_tokkind_t kind;
    uint16_t value;                     /* DTOK_NUMB */
    unsigned char ch;                   /* DTOK_SPECL */
    unsigned char text[DRASM_ACMAX + 1];/* DTOK_IDEN / DTOK_STRNG (NUL-terminated) */
    unsigned len;                       /* length of text (may exceed on overflow) */
    char err;                           /* 'V', 'O', or 0 for this token */
} drasm_token_t;

typedef struct {
    const unsigned char *src; /* source buffer (not necessarily NUL-terminated) */
    size_t len;               /* length of src in bytes */
    size_t pos;               /* current read offset */
    unsigned char lastc;      /* last *significant* char consumed (for col-1 '*') */

    /* LF-consumption hook (DRI QBUFF print flush). Fired whenever the scanner
     * consumes an LF, from ANY caller — the main loop OR the expression
     * evaluator reading past its own line. This decouples the listing echo
     * flush (per physical line, on LF) from code generation (per statement),
     * which is what produces 2.0's read-ahead code lag. NULL = no hook. */
    void  (*on_lf)(void *ctx, size_t lf_pos); /* lf_pos = offset of the LF */
    void   *lf_ctx;
} drasm_scanner_t;

/* Initialize a scanner over `src` (len bytes). The buffer must outlive the
 * scanner. lastc starts as LF so a '*' in column 1 of line 1 is a comment. */
void drasm_scanner_init(drasm_scanner_t *s, const void *src, size_t len);

/* Scan the next token into *tok. Returns tok->kind (DTOK_EOF at end). */
drasm_tokkind_t drasm_scan(drasm_scanner_t *s, drasm_token_t *tok);

#endif /* DRASM_SCANNER_H */
