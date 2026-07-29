/* loadcom.c — byte-exact Intel HEX -> .COM loader (DRI LOAD RELOC/SETMEM).
 *
 * This is a faithful port of LOAD's RELOC procedure. RELOC scans records into a
 * 256-byte sliding buffer (MBUFF) whose low edge L trails the current load
 * address LA; whenever LA runs a full paragraph (256 bytes) ahead of L, the
 * older 128 bytes are flushed as one disk record and L advances by 128. We keep
 * the whole 64K memory in `image` instead of a 256-byte window, and we simulate
 * L and the paragraph count P exactly so RECORDS WRITTEN, the 128-byte padding,
 * and the INVERTED LOAD ADDRESS check reproduce LOAD to the byte.
 *
 * One deliberate divergence: gap bytes. For the contiguous images an assembler
 * normally emits, every byte from the first address to the last is written, so
 * `image` and MBUFF hold the same bytes. But where the HEX skips addresses -- a
 * DS reservation in the middle of a program, or out-of-order/backward records --
 * the real LOAD leaves those gap bytes as whatever remained in its *uninitialized*
 * MBUFF (stale machine RAM, not a function of the input). We zero-fill them
 * instead, so drasm's output is reproducible on any host. This was verified
 * against the real LOAD.COM under altairsim: contiguous images match to the byte;
 * gap bytes are the only difference, and only for programs with mid-image gaps.
 * The golden .com corpus therefore covers contiguous images only (see
 * tests/golden/harness.py hex_contiguity()).
 */
#include "drasm/loadcom.h"

#include <string.h>

/* MBUFF is 256 bytes in LOAD; LAST(MBUFF) == 255 is the flush threshold. */
#define MBUFF_LAST 255u
#define PARAGRAPH  128u

/* A cursor over the HEX text that folds bytes into a running checksum. Reading
 * past the end yields EOFILE (1AH), exactly as LOAD's buffer padding does, so a
 * truncated record naturally trips READHEX's INVALID HEX DIGIT path. */
typedef struct {
    const char *p;
    const char *end;
    uint8_t     cs;   /* running checksum */
    int         bad;  /* set once a non-[0-9A-F] digit is seen (READHEX) */
} ld_reader;

static uint8_t rd_char(ld_reader *s)
{
    if (s->p >= s->end)
        return 0x1A; /* EOFILE — READHEX will reject it as an invalid digit */
    return (uint8_t)*s->p++;
}

/* READHEX: accept only '0'-'9' and uppercase 'A'-'F' (LOAD's exact predicate).
 * On any other character, latch s->bad and return 0. */
static uint8_t rd_hex(ld_reader *s)
{
    uint8_t h = rd_char(s);
    if ((uint8_t)(h - '0') <= 9)
        return (uint8_t)(h - '0');
    if ((uint8_t)(h - 'A') > 5) {
        s->bad = 1;
        return 0;
    }
    return (uint8_t)(h - 'A' + 10);
}

/* READBYTE: two hex digits, high nibble first. */
static uint8_t rd_byte(ld_reader *s)
{
    uint8_t hi = rd_hex(s);
    uint8_t lo = rd_hex(s);
    return (uint8_t)((hi << 4) | lo);
}

/* READCS: READBYTE while folding the value into the checksum. */
static uint8_t rd_cs(ld_reader *s)
{
    uint8_t b = rd_byte(s);
    s->cs = (uint8_t)(s->cs + b);
    return b;
}

int drasm_load_run(const char *hex, size_t len, uint8_t *image,
                   drasm_load_result_t *r)
{
    memset(image, 0, 65536);
    memset(r, 0, sizeof *r);

    ld_reader s = { hex, hex + len, 0, 0 };

    /* RELOC state. LA/L are kept wide so paragraph flushing cannot wrap while
     * padding past a high final address; record addresses stay 16-bit. LOAD
     * starts LA at the TPA, so a fault before the first address is read reports
     * LOAD ADDRESS 0100. */
    unsigned long la = DRASM_LOAD_TPA;
    unsigned long l  = DRASM_LOAD_TPA; /* flush watermark: base of the window  */
    unsigned      p  = 0;              /* paragraphs (128-byte records) written */
    uint16_t      sa = 0, fa = 0, nb = 0;
    int           have_sa = 0;

    for (;;) {
        /* Scan to the next ':'. On well-formed input the zero-length record
         * ends the loop first; running out of text here means the stream had no
         * terminator, so we stop cleanly rather than spin like LOAD would. */
        int found = 0;
        while (s.p < s.end) {
            if ((uint8_t)*s.p++ == ':') { found = 1; break; }
        }
        if (!found)
            break;

        s.cs = 0;
        uint8_t rl = rd_cs(&s);
        if (s.bad) {
            r->error = DRASM_LOAD_ERR_HEX_DIGIT;
            r->err_load_addr = (uint16_t)la;
            r->err_addr = (uint16_t)la;
            return 1;
        }
        if (rl == 0)
            break; /* FIN: zero byte-count record terminates the load */

        nb = (uint16_t)(nb + rl);

        uint8_t ah = rd_cs(&s);
        uint8_t al = rd_cs(&s);
        uint16_t ta = (uint16_t)((ah << 8) | al);
        la = ta;
        if (!have_sa) { sa = ta; have_sa = 1; }

        (void)rd_cs(&s); /* record type: read into checksum, then ignored */
        if (s.bad) {
            r->error = DRASM_LOAD_ERR_HEX_DIGIT;
            r->err_load_addr = ta;
            r->err_addr = (uint16_t)la;
            return 1;
        }

        for (unsigned i = 0; i < rl; i++) {
            uint8_t b = rd_cs(&s);
            if (s.bad) {
                r->error = DRASM_LOAD_ERR_HEX_DIGIT;
                r->err_load_addr = ta;
                r->err_addr = (uint16_t)la;
                return 1;
            }
            /* SETMEM(b): reject a backward address, flush full paragraphs, store. */
            if (la < l) {
                r->error = DRASM_LOAD_ERR_INVERTED;
                r->err_load_addr = ta;
                r->err_addr = (uint16_t)la;
                return 1;
            }
            while (la > l + MBUFF_LAST) { l += PARAGRAPH; p++; }
            if (la < 65536)
                image[la] = b;
            la++;
        }
        if ((uint16_t)la > fa)
            fa = (uint16_t)(la - 1);

        uint8_t cc = rd_byte(&s); /* checksum byte: compared, not folded */
        if (s.bad) {
            r->error = DRASM_LOAD_ERR_HEX_DIGIT;
            r->err_load_addr = ta;
            r->err_addr = (uint16_t)la;
            return 1;
        }
        if ((uint8_t)(s.cs + cc) != 0) {
            r->error = DRASM_LOAD_ERR_CHECKSUM;
            r->err_load_addr = ta;
            r->err_addr = (uint16_t)la;
            return 1;
        }
    }

    /* FIN: pad the final partial paragraph with zeros so the flush watermark L
     * catches up to LA, forcing the last 128-byte record out (SETMEM(0) loop). */
    unsigned long ta_end = la;
    while (l < ta_end) {
        while (la > l + MBUFF_LAST) { l += PARAGRAPH; p++; }
        la++;
    }

    r->first_addr = sa;
    r->last_addr  = fa;
    r->bytes_read = nb;
    r->records    = p;
    r->com_size   = (size_t)p * PARAGRAPH;
    r->error      = DRASM_LOAD_OK;
    return 0;
}

void drasm_load_print_stats(FILE *out, const drasm_load_result_t *r)
{
    /* Verbatim DRI labels/spacing (PRINTADDR = 4 hex, PRINTHEX(P) = 2 hex). The
     * original prefixes each with CRLF on the CP/M console; on a modern stdout
     * we render one statistic per line, matching asm's footer convention. */
    fprintf(out, "FIRST ADDRESS %04X\n", r->first_addr);
    fprintf(out, "LAST  ADDRESS %04X\n", r->last_addr);
    fprintf(out, "BYTES READ    %04X\n", r->bytes_read);
    fprintf(out, "RECORDS WRITTEN %02X\n", (uint8_t)r->records);
}
