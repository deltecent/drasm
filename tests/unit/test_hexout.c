/* Unit tests for the Intel HEX writer (spec §14). */
#include "drasm/hexout.h"
#include "test_util.h"

#include <string.h>

/* Run a sequence of (addr,byte) emits through the writer into an in-memory
 * buffer via a temp file, finish with `epc`, and return the text. */
static void emit_all(const uint16_t *addr, const uint8_t *byte, unsigned n,
                     uint16_t epc, char *out, size_t outsz)
{
    FILE *f = tmpfile();
    drasm_hexwriter_t w;
    drasm_hex_init(&w, f);
    for (unsigned i = 0; i < n; i++)
        drasm_hex_emit(&w, addr[i], byte[i]);
    drasm_hex_finish(&w, epc);
    fflush(f);
    rewind(f);
    size_t got = fread(out, 1, outsz - 1, f);
    out[got] = '\0';
    fclose(f);
}

static void test_smoke_record(void)
{
    /* :030100003E05C9F0 + terminator :0000000000  (spec §14 verified sample) */
    uint16_t addr[] = {0x0100, 0x0101, 0x0102};
    uint8_t  byte[] = {0x3E, 0x05, 0xC9};
    char out[256];
    emit_all(addr, byte, 3, 0x0000, out, sizeof out);
    CHECK(strcmp(out,
        ":030100003E05C9F0\r\n"
        ":0000000000\r\n") == 0);
}

static void test_end_operand_terminator(void)
{
    /* END 100H -> terminating record carries EPC=0100: :00010000FF */
    uint16_t addr[] = {0x0100};
    uint8_t  byte[] = {0xFF};
    char out[256];
    emit_all(addr, byte, 1, 0x0100, out, sizeof out);
    CHECK(strcmp(out,
        ":01010000FFFF\r\n"
        ":00010000FF\r\n") == 0);
}

static void test_flush_on_16_bytes(void)
{
    /* 17 sequential bytes -> a full 16-byte record then a 1-byte record. */
    uint16_t addr[17];
    uint8_t  byte[17];
    for (unsigned i = 0; i < 17; i++) { addr[i] = (uint16_t)i; byte[i] = (uint8_t)i; }
    char out[512];
    emit_all(addr, byte, 17, 0x0000, out, sizeof out);
    CHECK(strncmp(out, ":10000000", 9) == 0);          /* LL=10 at addr 0000 */
    CHECK(strstr(out, "\r\n:01001000") != NULL);       /* LL=01 at addr 0010 */
}

static void test_flush_on_gap(void)
{
    /* A non-sequential address forces an early flush (DHEX FPC vs BPC+DBL). */
    uint16_t addr[] = {0x0000, 0x0001, 0x0100};
    uint8_t  byte[] = {0xAA, 0xBB, 0xCC};
    char out[256];
    emit_all(addr, byte, 3, 0x0000, out, sizeof out);
    CHECK(strncmp(out, ":020000", 7) == 0);            /* first record LL=02 */
    CHECK(strstr(out, "\r\n:0101000") != NULL);        /* second at addr 0100 */
}

int main(void)
{
    test_smoke_record();
    test_end_operand_terminator();
    test_flush_on_16_bytes();
    test_flush_on_gap();
    TEST_MAIN_RETURN();
}
