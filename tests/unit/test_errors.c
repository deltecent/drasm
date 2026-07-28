/* Unit tests for the errors module (spec §16): flag table, fatal messages,
 * and the console end-of-assembly footer. */
#include "drasm/errors.h"
#include "drasm/symbols.h"
#include "test_util.h"

#include <string.h>

static void snap(FILE *f, char *out, size_t outsz)
{
    fflush(f);
    rewind(f);
    size_t got = fread(out, 1, outsz - 1, f);
    out[got] = '\0';
    fclose(f);
}

static void test_flag_table_has_all_twelve(void)
{
    const drasm_error_flag_t *t = drasm_error_flags();
    unsigned n = 0;
    for (const drasm_error_flag_t *f = t; f->flag; f++)
        n++;
    CHECK_EQ_INT(n, 12);
    /* Every documented flag character resolves to a description. */
    const char *all = "DELNOPRVCSBU";
    for (const char *c = all; *c; c++)
        CHECK(drasm_error_flag_desc(*c) != NULL);
    /* An unknown flag returns NULL. */
    CHECK(drasm_error_flag_desc('Z') == NULL);
}

static void test_fatal_messages_verbatim(void)
{
    CHECK(strcmp(drasm_fatal_message(DRASM_FATAL_NO_SOURCE),
                 "NO SOURCE FILE PRESENT") == 0);
    CHECK(strcmp(drasm_fatal_message(DRASM_FATAL_NO_DIR_SPACE),
                 "NO DIRECTORY SPACE") == 0);
    CHECK(strcmp(drasm_fatal_message(DRASM_FATAL_NAME_ERROR),
                 "SOURCE FILE NAME ERROR") == 0);
    CHECK(strcmp(drasm_fatal_message(DRASM_FATAL_READ_ERROR),
                 "SOURCE FILE READ ERROR") == 0);
    CHECK(strcmp(drasm_fatal_message(DRASM_FATAL_WRITE_ERROR),
                 "OUTPUT FILE WRITE ERROR") == 0);
    CHECK(strcmp(drasm_fatal_message(DRASM_FATAL_CANNOT_CLOSE),
                 "CANNOT CLOSE FILES") == 0);
    CHECK(strcmp(drasm_fatal_message(DRASM_FATAL_SYMTAB_OVERFLOW),
                 "SYMBOL TABLE OVERFLOW") == 0);
}

static void test_print_fatal_appends_newline(void)
{
    FILE *f = tmpfile();
    drasm_print_fatal(f, DRASM_FATAL_NO_SOURCE);
    char out[64];
    snap(f, out, sizeof out);
    CHECK(strcmp(out, "NO SOURCE FILE PRESENT\n") == 0);
}

static void test_footer_format(void)
{
    /* Small table -> USE FACTOR 000, matching real 2.0 for SMOKE/DATA. */
    drasm_symtab_t s;
    drasm_symtab_init(&s);
    FILE *f = tmpfile();
    drasm_print_footer(f, 0x012A, &s);
    char out[128];
    snap(f, out, sizeof out);
    CHECK(strcmp(out, "012A\n"
                      "000H USE FACTOR\n"
                      "END OF ASSEMBLY\n") == 0);
    drasm_symtab_free(&s);
}

int main(void)
{
    test_flag_table_has_all_twelve();
    test_fatal_messages_verbatim();
    test_print_fatal_appends_newline();
    test_footer_format();
    TEST_MAIN_RETURN();
}
