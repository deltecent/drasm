/* Unit tests for the symbol table (spec §15). */
#include "drasm/symbols.h"
#include "test_util.h"

#include <string.h>

static void test_hash_matches_original(void)
{
    /* hash = (Σ printname bytes) AND 127 */
    CHECK_EQ_INT(drasm_sym_hash("A"), 'A' & 127);          /* 65 */
    CHECK_EQ_INT(drasm_sym_hash("AB"), ('A' + 'B') & 127); /* 131 & 127 = 3 */
    CHECK_EQ_INT(drasm_sym_hash(""), 0);
}

static void test_intern_and_find(void)
{
    drasm_symtab_t t;
    drasm_symtab_init(&t);

    drasm_symbol_t *a = drasm_sym_intern(&t, "START");
    CHECK(a != NULL);
    CHECK_EQ_INT(a->type, DSYM_UNDEF);
    CHECK_EQ_INT(a->defined_pass, -1);
    CHECK_EQ_INT(t.count, 1);
    /* entry accounting: 5 overhead + 5 name bytes */
    CHECK_EQ_INT((long)t.bytes, DRASM_SYM_OVERHEAD + 5);

    /* interning the same name returns the same entry */
    drasm_symbol_t *a2 = drasm_sym_intern(&t, "START");
    CHECK(a2 == a);
    CHECK_EQ_INT(t.count, 1);

    a->type = DSYM_PLABEL;
    a->value = 0x0100;
    CHECK(drasm_sym_find(&t, "START") == a);
    CHECK_EQ_INT(drasm_sym_find(&t, "START")->value, 0x0100);
    CHECK(drasm_sym_find(&t, "MISSING") == NULL);

    drasm_symtab_free(&t);
}

static void test_name_capped_at_16(void)
{
    drasm_symtab_t t;
    drasm_symtab_init(&t);
    /* 20-char name is capped to 16 both on store and on lookup */
    drasm_symbol_t *e = drasm_sym_intern(&t, "ABCDEFGHIJKLMNOPQRST");
    CHECK(e != NULL);
    CHECK_EQ_INT(e->len, DRASM_SYM_MAXNAME);
    CHECK(strcmp(e->name, "ABCDEFGHIJKLMNOP") == 0);
    /* a different 20-char string sharing the first 16 chars collides to same */
    CHECK(drasm_sym_intern(&t, "ABCDEFGHIJKLMNOPZZZZ") == e);
    CHECK_EQ_INT(t.count, 1);
    drasm_symtab_free(&t);
}

static void test_collision_chain(void)
{
    drasm_symtab_t t;
    drasm_symtab_init(&t);
    /* "AB" and "BA" have the same byte sum -> same bucket */
    CHECK_EQ_INT(drasm_sym_hash("AB"), drasm_sym_hash("BA"));
    drasm_symbol_t *ab = drasm_sym_intern(&t, "AB");
    drasm_symbol_t *ba = drasm_sym_intern(&t, "BA");
    CHECK(ab != ba);
    CHECK(drasm_sym_find(&t, "AB") == ab);
    CHECK(drasm_sym_find(&t, "BA") == ba);
    CHECK_EQ_INT(t.count, 2);
    drasm_symtab_free(&t);
}

int main(void)
{
    test_hash_matches_original();
    test_intern_and_find();
    test_name_capped_at_16();
    test_collision_chain();
    TEST_MAIN_RETURN();
}
