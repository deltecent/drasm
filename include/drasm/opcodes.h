/* opcodes.h — reserved-word / opcode tables (spec §12, mirrors DRI AS4SEAR).
 *
 * A single flat table of every reserved identifier the assembler recognizes:
 * registers, operator words (MOD/SHL/…), pseudo-ops, and machine mnemonics
 * (including the synthesized Jcc/Ccc/Rcc conditional forms). Each entry yields a
 * (type, category, value) triple straight from the TV1–TV5 vectors:
 *
 *   - DRW_REG    : value = register encoding 0..7.
 *   - DRW_OPER   : value = operator id (only meaningful to the evaluator).
 *   - DRW_PSEUDO : value = pseudo-op case index 1..12 (see PT_* below).
 *   - DRW_INSN   : cat = O1..O15 code-gen category, value = base opcode byte.
 *
 * The evaluator resolves a reserved word appearing in an operand through
 * drasm_resolve_reserved(): a mnemonic evaluates to its base opcode byte
 * (e.g. MOV -> 40H, spec §3), and a pseudo-op there is illegal.
 */
#ifndef DRASM_OPCODES_H
#define DRASM_OPCODES_H

#include <stdint.h>

typedef enum {
    DRW_NONE = 0, /* not a reserved word */
    DRW_REG,      /* register name (RT) */
    DRW_OPER,     /* operator word (X3/X4/X5/X9/X10/X11/X12) */
    DRW_PSEUDO,   /* pseudo-op (PT) */
    DRW_INSN      /* machine instruction (O1..O15) */
} drasm_rwtype_t;

/* Pseudo-op case indices (PTTAB order in AS6MAIN / TV values in AS4SEAR). */
enum {
    PT_DB = 1, PT_DS = 2, PT_DW = 3, PT_END = 4, PT_ENDIF = 5, PT_ENDM = 6,
    PT_EQU = 7, PT_IF = 8, PT_MACRO = 9, PT_ORG = 10, PT_SET = 11, PT_TITLE = 12
};

/* Code-gen categories O1..O15 (spec §12). */
enum {
    OC_SIMPLE = 1,  /* O1  no operand */
    OC_LXI    = 2,  /* O2  rp,e16 */
    OC_DAD    = 3,  /* O3  rp */
    OC_PUSH   = 4,  /* O4  rp {B,D,H,PSW} */
    OC_JMP    = 5,  /* O5  e16 (JMP/CALL/Jcc/Ccc) */
    OC_MOV    = 6,  /* O6  r,r */
    OC_MVI    = 7,  /* O7  r,e8 */
    OC_ACCI   = 8,  /* O8  e8 (acc immediate) */
    OC_LDAX   = 9,  /* O9  rp {B,D} */
    OC_LHLD   = 10, /* O10 e16 (LHLD/SHLD/LDA/STA) */
    OC_ACCR   = 11, /* O11 r (acc-register ALU) */
    OC_INR    = 12, /* O12 r (INR/DCR) */
    OC_INX    = 13, /* O13 rp {B,D,H,SP} */
    OC_RST    = 14, /* O14 e3 */
    OC_IN     = 15  /* O15 e8 (IN/OUT) */
};

typedef struct {
    drasm_rwtype_t type;
    uint8_t cat;   /* O1..O15 for DRW_INSN; else 0 */
    uint8_t value; /* base opcode byte / register value / pseudo index */
} drasm_rwinfo_t;

/* Look up `name` (already upper-cased) in the reserved-word table. Returns 1
 * and fills *info on a match, 0 otherwise. */
int drasm_reserved_lookup(const char *name, drasm_rwinfo_t *info);

/* Evaluator hook (drasm_word_resolver_t): resolve a reserved word used in an
 * operand. Returns 1 and sets *out for a machine mnemonic (base opcode byte);
 * returns 2 for a pseudo-op (illegal in an expression -> 'E'); 0 otherwise.
 * Registers and operator words are handled by the evaluator itself and never
 * reach here. `ctx` is unused. */
int drasm_resolve_reserved(void *ctx, const char *name, uint16_t *out);

#endif /* DRASM_OPCODES_H */
