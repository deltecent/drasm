/* scanner.c — token scanner (spec §11, mirrors DRI AS2SCAN). See scanner.h. */
#include "drasm/scanner.h"

#define CH_CR  0x0D
#define CH_LF  0x0A
#define CH_EOF 0x1A
#define CH_TAB 0x09

/* Radix values (STYPE), identical to the original BINV/OCTV/DECV/HEXV. */
enum { RADIX_BIN = 2, RADIX_OCT = 8, RADIX_DEC = 10, RADIX_HEX = 16 };

void drasm_scanner_init(drasm_scanner_t *s, const void *src, size_t len)
{
    s->src = (const unsigned char *)src;
    s->len = len;
    s->pos = 0;
    s->lastc = CH_LF; /* line 1 counts as column-1 for a leading '*' */
    s->on_lf = NULL;
    s->lf_ctx = NULL;
}

/* Raw peek/advance over the source buffer. Past the end reads as EOF. */
static int peek(const drasm_scanner_t *s)
{
    return (s->pos < s->len) ? s->src[s->pos] : CH_EOF;
}

static int advance(drasm_scanner_t *s)
{
    int c = peek(s);
    if (s->pos < s->len)
        s->pos++;
    return c;
}

/* Upper-case fold, matching TRANS (only 'a'..'z'). */
static int fold(int c)
{
    return (c >= 'a' && c <= 'z') ? (c & 0x5F) : c;
}

static int is_blank(int c) { return c == ' ' || c == CH_TAB || c == 0; }
static int is_digit(int c) { return c >= '0' && c <= '9'; }
static int is_letter(int c) { return c >= 'A' && c <= 'Z'; } /* post-fold */
static int is_hexdig(int c) { return is_digit(c) || (c >= 'A' && c <= 'F'); }

/* EOLT: comment bodies stop at CR, '!' or EOF (LF only appears after CR in the
 * CR/LF sources ASM consumes; physical end also stops us so we never overrun). */
static int comment_stop(int c)
{
    return c == CH_CR || c == '!' || c == CH_EOF;
}

/* Append a raw byte to the token accumulator, honoring ACMAX overflow (which
 * wraps the length back to 0 and raises 'O', exactly like SAVER). */
static void accum(drasm_token_t *tok, int c)
{
    if (tok->len >= DRASM_ACMAX) {
        tok->err = 'O';
        tok->len = 0;
    }
    tok->text[tok->len++] = (unsigned char)c;
}

/* Convert the accumulated digit string in tok->text (length tok->len) using
 * `radix`, matching NCON: normalize each char, flag 'V' on digit >= radix, and
 * accumulate mod 65536. */
static void number_convert(drasm_token_t *tok, int radix)
{
    uint16_t value = 0;
    for (unsigned i = 0; i < tok->len; i++) {
        int c = tok->text[i];
        int d = (c >= 'A') ? (c - 'A' + 10) : (c - '0');
        if (d >= radix && tok->err == 0)
            tok->err = 'V';
        value = (uint16_t)(value * (uint16_t)radix + (uint16_t)d);
    }
    tok->value = value;
}

/* Scan an identifier: letters/digits, '$' dropped, folded to upper case. */
static void scan_iden(drasm_scanner_t *s, drasm_token_t *tok)
{
    tok->kind = DTOK_IDEN;
    for (;;) {
        int c = fold(peek(s));
        if (c == '$') { advance(s); continue; }
        if (!is_letter(c) && !is_digit(c))
            break;
        accum(tok, c);
        advance(s);
    }
    tok->text[tok->len <= DRASM_ACMAX ? tok->len : DRASM_ACMAX] = 0;
    s->lastc = (unsigned char)fold(s->pos ? s->src[s->pos - 1] : CH_LF);
}

/* Scan a number: accumulate hex digits, '$' dropped, then determine radix from
 * a trailing H/O/Q lookahead or a trailing B/D on the last accumulated char. */
static void scan_numb(drasm_scanner_t *s, drasm_token_t *tok)
{
    tok->kind = DTOK_NUMB;
    for (;;) {
        int c = fold(peek(s));
        if (c == '$') { advance(s); continue; }
        if (!is_hexdig(c))
            break;
        accum(tok, c);
        advance(s);
    }

    int radix = RADIX_DEC;
    int look = fold(peek(s));
    if (look == 'O' || look == 'Q') {
        radix = RADIX_OCT;
        advance(s); /* suffix consumed */
    } else if (look == 'H') {
        radix = RADIX_HEX;
        advance(s);
    } else {
        /* radix from the last accumulated char */
        int last = tok->len ? tok->text[tok->len - 1] : 0;
        if (last == 'B') {
            radix = RADIX_BIN;
            if (tok->len) tok->len--; /* drop the 'B' */
        } else if (last == 'D') {
            radix = RADIX_DEC;
            if (tok->len) tok->len--; /* drop the 'D' */
        }
    }
    number_convert(tok, radix);
    s->lastc = (unsigned char)fold(s->pos ? s->src[s->pos - 1] : CH_LF);
}

/* Scan a string: opening quote already consumed. '' -> one ', CR -> 'O'. */
static void scan_strng(drasm_scanner_t *s, drasm_token_t *tok)
{
    tok->kind = DTOK_STRNG;
    for (;;) {
        int c = peek(s); /* no case folding inside strings */
        if (c == CH_CR || c == CH_EOF) {
            tok->err = 'O'; /* unterminated */
            break;
        }
        if (c == '\'') {
            advance(s);
            if (peek(s) == '\'') { /* doubled quote -> literal ' */
                accum(tok, '\'');
                advance(s);
                continue;
            }
            break; /* closing quote */
        }
        accum(tok, c);
        advance(s);
    }
    tok->text[tok->len <= DRASM_ACMAX ? tok->len : DRASM_ACMAX] = 0;
    s->lastc = '\'';
}

drasm_tokkind_t drasm_scan(drasm_scanner_t *s, drasm_token_t *tok)
{
    tok->kind = DTOK_EOF;
    tok->value = 0;
    tok->ch = 0;
    tok->len = 0;
    tok->text[0] = 0;
    tok->err = 0;

    /* Deblank, stripping comments. lastc is NOT updated while skipping blanks,
     * so a '*' after only leading blanks is still a column-1 comment. */
    for (;;) {
        int c = peek(s);
        if (is_blank(c)) { advance(s); continue; }
        if (c == ';') { /* comment to end of line */
            while (!comment_stop(peek(s)))
                advance(s);
            continue;
        }
        if (c == '*' && s->lastc == CH_LF) { /* Processor-Tech column-1 comment */
            while (!comment_stop(peek(s)))
                advance(s);
            continue;
        }
        break;
    }

    int c = fold(peek(s));
    if (c == CH_EOF) {
        s->lastc = CH_EOF;
        return (tok->kind = DTOK_EOF);
    }
    if (is_letter(c)) {
        scan_iden(s, tok);
        return tok->kind;
    }
    if (is_digit(c)) {
        scan_numb(s, tok);
        return tok->kind;
    }
    if (peek(s) == '\'') { /* raw peek: apostrophe is never folded away */
        advance(s); /* consume opening quote */
        scan_strng(s, tok);
        return tok->kind;
    }

    /* Special character (includes CR, LF, '!'). */
    advance(s);
    tok->kind = DTOK_SPECL;
    tok->ch = (unsigned char)c;
    s->lastc = (unsigned char)c;
    /* LF triggers the print-buffer flush, wherever it is consumed from. */
    if (c == CH_LF && s->on_lf)
        s->on_lf(s->lf_ctx, s->pos - 1);
    return tok->kind;
}
