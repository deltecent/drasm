/* Unit tests for the Intel HEX -> .COM loader (DRI LOAD RELOC/SETMEM). */
#include "drasm/hexout.h"
#include "drasm/loadcom.h"
#include "test_util.h"

#include <stdlib.h>
#include <string.h>

/* A single 3-byte data record at 0100H plus the zero-length terminator, exactly
 * as the hexout smoke test produces (checksum F0). */
static const char REC3[] =
    ":030100003E05C9F0\r\n"
    ":0000000000\r\n";

static void test_basic_record(void)
{
    uint8_t *img = malloc(65536);
    drasm_load_result_t r;
    int rc = drasm_load_run(REC3, strlen(REC3), img, &r);
    CHECK(rc == 0);
    CHECK(r.error == DRASM_LOAD_OK);
    CHECK(img[0x0100] == 0x3E);
    CHECK(img[0x0101] == 0x05);
    CHECK(img[0x0102] == 0xC9);
    CHECK(r.first_addr == 0x0100);
    CHECK(r.last_addr == 0x0102);
    CHECK(r.bytes_read == 0x0003);
    CHECK(r.records == 1);
    CHECK(r.com_size == 128);
    free(img);
}

static void test_empty_stream(void)
{
    /* A bare terminator loads nothing: zero records, zero-length COM. */
    static const char none[] = ":0000000000\r\n";
    uint8_t *img = malloc(65536);
    drasm_load_result_t r;
    int rc = drasm_load_run(none, strlen(none), img, &r);
    CHECK(rc == 0);
    CHECK(r.records == 0);
    CHECK(r.com_size == 0);
    free(img);
}

static void test_checksum_error(void)
{
    /* Same record with the checksum byte corrupted (F0 -> F1). */
    static const char bad[] =
        ":030100003E05C9F1\r\n"
        ":0000000000\r\n";
    uint8_t *img = malloc(65536);
    drasm_load_result_t r;
    int rc = drasm_load_run(bad, strlen(bad), img, &r);
    CHECK(rc != 0);
    CHECK(r.error == DRASM_LOAD_ERR_CHECKSUM);
    CHECK(r.err_load_addr == 0x0100);
    CHECK(r.err_addr == 0x0103);
    free(img);
}

static void test_invalid_hex_digit(void)
{
    /* A lowercase / non-[0-9A-F] digit in the data trips READHEX. */
    static const char bad[] =
        ":030100003E05CgF0\r\n"
        ":0000000000\r\n";
    uint8_t *img = malloc(65536);
    drasm_load_result_t r;
    int rc = drasm_load_run(bad, strlen(bad), img, &r);
    CHECK(rc != 0);
    CHECK(r.error == DRASM_LOAD_ERR_HEX_DIGIT);
    free(img);
}

static void test_inverted_load_address(void)
{
    /* Record 1 at 0300H pushes the flush watermark past 0100H; record 2 back at
     * 0100H then falls below it -> INVERTED LOAD ADDRESS. */
    static const char inv[] =
        ":01030000AA52\r\n"
        ":01010000BB43\r\n"
        ":0000000000\r\n";
    uint8_t *img = malloc(65536);
    drasm_load_result_t r;
    int rc = drasm_load_run(inv, strlen(inv), img, &r);
    CHECK(rc != 0);
    CHECK(r.error == DRASM_LOAD_ERR_INVERTED);
    CHECK(r.err_addr == 0x0100);
    free(img);
}

/* Emit `n` sequential bytes at 0100H through the HEX writer, then load them back
 * and confirm the round trip reconstructs the image with 128-byte padding. */
static void roundtrip(unsigned n, unsigned expect_records)
{
    char *hex = malloc(64 + n * 8);
    FILE *f = tmpfile();
    drasm_hexwriter_t w;
    drasm_hex_init(&w, f);
    for (unsigned i = 0; i < n; i++)
        drasm_hex_emit(&w, (uint16_t)(0x0100 + i), (uint8_t)i);
    drasm_hex_finish(&w, 0x0100);
    fflush(f);
    rewind(f);
    size_t got = fread(hex, 1, 64 + n * 8 - 1, f);
    hex[got] = '\0';
    fclose(f);

    uint8_t *img = malloc(65536);
    drasm_load_result_t r;
    int rc = drasm_load_run(hex, got, img, &r);
    CHECK(rc == 0);
    for (unsigned i = 0; i < n; i++)
        CHECK(img[0x0100 + i] == (uint8_t)i);
    CHECK(r.records == expect_records);
    CHECK(r.com_size == (size_t)expect_records * 128);
    CHECK(r.last_addr == (uint16_t)(0x0100 + n - 1));
    free(img);
    free(hex);
}

static void test_padding_roundtrip(void)
{
    roundtrip(1, 1);     /* 1 byte  -> one 128-byte record   */
    roundtrip(128, 1);   /* exactly one full record          */
    roundtrip(129, 2);   /* spills into a second record      */
    roundtrip(200, 2);   /* 200 bytes -> 256-byte COM        */
}

int main(void)
{
    test_basic_record();
    test_empty_stream();
    test_checksum_error();
    test_invalid_hex_digit();
    test_inverted_load_address();
    test_padding_roundtrip();
    TEST_MAIN_RETURN();
}
