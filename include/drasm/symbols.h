/* symbols.h — symbol table for drasm (spec §15, mirrors DRI AS3SYM).
 *
 * The original keeps a 128-bucket hash table (hash = (Σ printname bytes) AND
 * 127) whose entries are [2B link][1B type:len][N name bytes][2B value]. We keep
 * the same hashing and the same 5-byte-plus-name entry accounting so the USE
 * FACTOR geometry (SYTOP-SYBAS) can be reproduced byte-exactly later, but expose
 * a clean C API.
 *
 * Names are already upper-cased and '$'-stripped by the scanner; the table caps
 * them at DRASM_SYM_MAXNAME (16) chars, matching the low-nibble length field.
 */
#ifndef DRASM_SYMBOLS_H
#define DRASM_SYMBOLS_H

#include <stddef.h>
#include <stdint.h>

#define DRASM_SYM_HASHSIZE 128
#define DRASM_SYM_MAXNAME  16
#define DRASM_SYM_OVERHEAD 5 /* 2B link + 1B type:len + 2B value */

/* Type nibble values, matching the original packing (high nibble of type:len).
 * ASM only ever distinguishes undefined / label / EQU / SET for L,P,U errors. */
typedef enum {
    DSYM_UNDEF  = 0x0, /* referenced but not yet defined */
    DSYM_PLABEL = 0x1, /* program label (code) */
    DSYM_DLABEL = 0x2, /* data label */
    DSYM_EQU    = 0x4, /* EQU — fixed */
    DSYM_SET    = 0x5  /* SET — reassignable */
} drasm_symtype_t;

typedef struct drasm_symbol {
    struct drasm_symbol *next;               /* hash-collision chain */
    char           name[DRASM_SYM_MAXNAME + 1]; /* upper-cased, NUL-terminated */
    unsigned       len;                      /* strlen(name), 1..16 */
    uint16_t       value;
    drasm_symtype_t type;
    int            defined_pass;             /* pass in which value was last set, or -1 */
} drasm_symbol_t;

typedef struct {
    drasm_symbol_t *heads[DRASM_SYM_HASHSIZE];
    size_t count;    /* number of entries */
    size_t bytes;    /* Σ (OVERHEAD + name len) — models SYTOP-SYBAS */
    int    overflow; /* set if an allocation failed (fatal SYMBOL TABLE OVERFLOW) */
} drasm_symtab_t;

/* Hash a name exactly as the original: (Σ bytes) AND 127. */
unsigned drasm_sym_hash(const char *name);

void drasm_symtab_init(drasm_symtab_t *t);
void drasm_symtab_free(drasm_symtab_t *t);

/* Look up `name`; returns NULL if absent. */
drasm_symbol_t *drasm_sym_find(drasm_symtab_t *t, const char *name);

/* Look up `name`, creating an undefined entry if absent. Returns NULL only on
 * table overflow (t->overflow is then set). */
drasm_symbol_t *drasm_sym_intern(drasm_symtab_t *t, const char *name);

#endif /* DRASM_SYMBOLS_H */
