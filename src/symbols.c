/* symbols.c — symbol table (spec §15, mirrors DRI AS3SYM). See symbols.h. */
#include "drasm/symbols.h"

#include <stdlib.h>
#include <string.h>

unsigned drasm_sym_hash(const char *name)
{
    unsigned sum = 0;
    for (const unsigned char *p = (const unsigned char *)name; *p; p++)
        sum += *p;
    return sum & 127u;
}

void drasm_symtab_init(drasm_symtab_t *t)
{
    memset(t->heads, 0, sizeof(t->heads));
    t->count = 0;
    t->bytes = 0;
    t->overflow = 0;
}

void drasm_symtab_free(drasm_symtab_t *t)
{
    for (unsigned i = 0; i < DRASM_SYM_HASHSIZE; i++) {
        drasm_symbol_t *e = t->heads[i];
        while (e) {
            drasm_symbol_t *next = e->next;
            free(e);
            e = next;
        }
        t->heads[i] = NULL;
    }
    t->count = 0;
    t->bytes = 0;
}

drasm_symbol_t *drasm_sym_find(drasm_symtab_t *t, const char *name)
{
    /* Compare against the capped (<=16 char) stored name. */
    char key[DRASM_SYM_MAXNAME + 1];
    size_t n = strlen(name);
    if (n > DRASM_SYM_MAXNAME)
        n = DRASM_SYM_MAXNAME;
    memcpy(key, name, n);
    key[n] = 0;

    for (drasm_symbol_t *e = t->heads[drasm_sym_hash(key)]; e; e = e->next)
        if (strcmp(e->name, key) == 0)
            return e;
    return NULL;
}

drasm_symbol_t *drasm_sym_intern(drasm_symtab_t *t, const char *name)
{
    drasm_symbol_t *e = drasm_sym_find(t, name);
    if (e)
        return e;

    e = (drasm_symbol_t *)calloc(1, sizeof(*e));
    if (!e) {
        t->overflow = 1;
        return NULL;
    }

    size_t n = strlen(name);
    if (n > DRASM_SYM_MAXNAME)
        n = DRASM_SYM_MAXNAME;
    memcpy(e->name, name, n);
    e->name[n] = 0;
    e->len = (unsigned)n;
    e->value = 0;
    e->type = DSYM_UNDEF;
    e->defined_pass = -1;

    unsigned h = drasm_sym_hash(e->name);
    e->next = t->heads[h];
    t->heads[h] = e;
    t->count++;
    t->bytes += DRASM_SYM_OVERHEAD + n;
    return e;
}
