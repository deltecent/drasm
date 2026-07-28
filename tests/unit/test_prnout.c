/* Unit tests for the .PRN listing writer (spec §14). */
#include "drasm/prnout.h"
#include "test_util.h"

#include <string.h>

/* Capture a listing writer's output via a temp file. */
static FILE *cap(drasm_listwriter_t *w)
{
    FILE *f = tmpfile();
    drasm_list_init(w, f);
    return f;
}

static void snap(FILE *f, char *out, size_t outsz)
{
    fflush(f);
    rewind(f);
    size_t got = fread(out, 1, outsz - 1, f);
    out[got] = '\0';
    fclose(f);
}

static void test_header_is_two_blank_lines(void)
{
    drasm_listwriter_t w;
    FILE *f = cap(&w);
    char out[64];
    snap(f, out, sizeof out);
    CHECK(strcmp(out, "\r\n\r\n") == 0);
}

static void test_instruction_line(void)
{
    /* MVI A,5 at 0100 -> bytes 3E 05, then verbatim source echo. */
    drasm_listwriter_t w;
    FILE *f = cap(&w);
    drasm_list_code(&w, 0x0100, 0x3E);
    drasm_list_code(&w, 0x0100, 0x05);
    drasm_list_flush(&w, ' ', "START:\tMVI\tA,5", 14);
    char out[128];
    snap(f, out, sizeof out);
    CHECK(strcmp(out, "\r\n\r\n"
                      " 0100 3E05      START:\tMVI\tA,5\r\n") == 0);
}

static void test_equ_line(void)
{
    /* EQU value in the address field with '=' at col 6. */
    drasm_listwriter_t w;
    FILE *f = cap(&w);
    drasm_list_equ(&w, 0x0010);
    drasm_list_flush(&w, ' ', "BASE\tEQU\t10H", 12);
    char out[128];
    snap(f, out, sizeof out);
    CHECK(strcmp(out, "\r\n\r\n"
                      " 0010 =         BASE\tEQU\t10H\r\n") == 0);
}

static void test_blank_and_comment_prefix(void)
{
    /* No address and no code -> a 16-space prefix precedes the echo. */
    drasm_listwriter_t w;
    FILE *f = cap(&w);
    drasm_list_flush(&w, ' ', ";x", 2);   /* comment line */
    drasm_list_flush(&w, ' ', "", 0);     /* blank source line */
    char out[128];
    snap(f, out, sizeof out);
    CHECK(strcmp(out, "\r\n\r\n"
                      "                ;x\r\n"
                      "                \r\n") == 0);
}

static void test_code_truncates_at_five_bytes(void)
{
    /* Only 5 bytes (10 hex cols) are listed; the rest are truncated. */
    drasm_listwriter_t w;
    FILE *f = cap(&w);
    uint8_t b[8] = {0x48, 0x65, 0x6C, 0x6C, 0x6F, 0x0D, 0x0A, 0x00};
    for (int i = 0; i < 8; i++)
        drasm_list_code(&w, 0x0105, b[i]);
    drasm_list_flush(&w, ' ', "STR:\tDB\t'Hello',0DH,0AH,0", 25);
    char out[128];
    snap(f, out, sizeof out);
    CHECK(strcmp(out, "\r\n\r\n"
                      " 0105 48656C6C6FSTR:\tDB\t'Hello',0DH,0AH,0\r\n") == 0);
}

static void test_error_flag_in_col0(void)
{
    drasm_listwriter_t w;
    FILE *f = cap(&w);
    drasm_list_code(&w, 0x0000, 0xC9);
    drasm_list_flush(&w, 'V', "\tRET", 4);
    char out[128];
    snap(f, out, sizeof out);
    CHECK(strcmp(out, "\r\n\r\n"
                      "V0000 C9        \tRET\r\n") == 0);
}

int main(void)
{
    test_header_is_two_blank_lines();
    test_instruction_line();
    test_equ_line();
    test_blank_and_comment_prefix();
    test_code_truncates_at_five_bytes();
    test_error_flag_in_col0();
    TEST_MAIN_RETURN();
}
