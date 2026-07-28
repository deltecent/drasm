/* hexout.c — byte-exact Intel HEX writer (spec §14, DRI AS1IO WHEX/DHEX). */
#include "drasm/hexout.h"

/* Write two uppercase hex digits of `v` and fold them into the running sum. */
static void put_byte(FILE *out, uint8_t v, uint8_t *sum)
{
    static const char HEX[] = "0123456789ABCDEF";
    putc(HEX[(v >> 4) & 0x0F], out);
    putc(HEX[v & 0x0F], out);
    *sum = (uint8_t)(*sum + v);
}

/* Emit the pending record (if any) as one Intel HEX data record and reset. */
static void flush(drasm_hexwriter_t *w)
{
    if (w->count == 0)
        return;

    uint8_t sum = 0;
    putc(':', w->out);
    put_byte(w->out, (uint8_t)w->count, &sum);
    put_byte(w->out, (uint8_t)(w->base >> 8), &sum);
    put_byte(w->out, (uint8_t)(w->base & 0xFF), &sum);
    put_byte(w->out, 0x00, &sum); /* record type: data */
    for (unsigned i = 0; i < w->count; i++)
        put_byte(w->out, w->buf[i], &sum);
    put_byte(w->out, (uint8_t)(-sum), &sum); /* checksum = (-sum) & 0FFH */
    putc('\r', w->out);
    putc('\n', w->out);

    w->count = 0;
}

void drasm_hex_init(drasm_hexwriter_t *w, FILE *out)
{
    w->out = out;
    w->base = 0;
    w->count = 0;
}

void drasm_hex_emit(void *ctx, uint16_t addr, uint8_t byte)
{
    drasm_hexwriter_t *w = ctx;

    /* Flush when the record is full or the address breaks sequence with the
     * current record's base+length (DHEX: FPC vs BPC+DBL). */
    if (w->count == sizeof w->buf ||
        (w->count != 0 && addr != (uint16_t)(w->base + w->count)))
        flush(w);

    if (w->count == 0)
        w->base = addr;
    w->buf[w->count++] = byte;
}

void drasm_hex_finish(drasm_hexwriter_t *w, uint16_t epc)
{
    flush(w);

    /* DRI terminating record: zero-length, address = END expression (EPC). */
    uint8_t sum = 0;
    putc(':', w->out);
    put_byte(w->out, 0x00, &sum);
    put_byte(w->out, (uint8_t)(epc >> 8), &sum);
    put_byte(w->out, (uint8_t)(epc & 0xFF), &sum);
    put_byte(w->out, 0x00, &sum);
    put_byte(w->out, (uint8_t)(-sum), &sum);
    putc('\r', w->out);
    putc('\n', w->out);
}
