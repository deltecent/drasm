/* opcodes.c — reserved-word / opcode table (spec §12, mirrors DRI AS4SEAR).
 *
 * The table is transcribed verbatim from the CHAR1–CHAR5 name vectors and the
 * TV1–TV5 type/value vectors of AS4SEAR.ASM. Single-character operators
 * (CR ( ) * + , - /) are SPECL tokens handled by the scanner/evaluator and are
 * intentionally omitted here — only identifier-form reserved words appear.
 *
 * The conditional Jcc/Ccc/Rcc mnemonics are not table entries in the original
 * (they are synthesized by PREFIX/SUFFIX); we list them explicitly with the
 * base bytes that synthesis produces (JNZ=C2/CNZ=C4/RNZ=C0 plus suffix<<3).
 */
#include "drasm/opcodes.h"

#include <string.h>

typedef struct {
    const char    *name;
    drasm_rwtype_t type;
    uint8_t        cat;
    uint8_t        value;
} entry_t;

#define REG(n, v)     { n, DRW_REG,    0,   (v) }
#define OPW(n)        { n, DRW_OPER,   0,   0 }
#define PSE(n, i)     { n, DRW_PSEUDO, 0,   (i) }
#define INS(n, c, b)  { n, DRW_INSN,   (c), (b) }

static const entry_t TABLE[] = {
    /* registers (RT) */
    REG("A", 7), REG("B", 0), REG("C", 1), REG("D", 2), REG("E", 3),
    REG("H", 4), REG("L", 5), REG("M", 6), REG("SP", 6), REG("PSW", 6),

    /* operator words (X3/X4/X5/X9/X10/X11/X12) */
    OPW("MOD"), OPW("SHL"), OPW("SHR"), OPW("NOT"),
    OPW("AND"), OPW("OR"), OPW("XOR"),

    /* pseudo-ops (PT, case index) */
    PSE("DB", PT_DB), PSE("DS", PT_DS), PSE("DW", PT_DW), PSE("END", PT_END),
    PSE("ENDIF", PT_ENDIF), PSE("ENDM", PT_ENDM), PSE("EQU", PT_EQU),
    PSE("IF", PT_IF), PSE("MACRO", PT_MACRO), PSE("ORG", PT_ORG),
    PSE("SET", PT_SET), PSE("TITLE", PT_TITLE),

    /* O1 — simple (no operand) */
    INS("NOP", OC_SIMPLE, 0x00), INS("RLC", OC_SIMPLE, 0x07),
    INS("RRC", OC_SIMPLE, 0x0F), INS("RAL", OC_SIMPLE, 0x17),
    INS("RAR", OC_SIMPLE, 0x1F), INS("DAA", OC_SIMPLE, 0x27),
    INS("CMA", OC_SIMPLE, 0x2F), INS("STC", OC_SIMPLE, 0x37),
    INS("CMC", OC_SIMPLE, 0x3F), INS("HLT", OC_SIMPLE, 0x76),
    INS("RET", OC_SIMPLE, 0xC9), INS("XCHG", OC_SIMPLE, 0xEB),
    INS("XTHL", OC_SIMPLE, 0xE3), INS("SPHL", OC_SIMPLE, 0xF9),
    INS("PCHL", OC_SIMPLE, 0xE9), INS("DI", OC_SIMPLE, 0xF3),
    INS("EI", OC_SIMPLE, 0xFB),

    /* O2 — LXI */
    INS("LXI", OC_LXI, 0x01),
    /* O3 — DAD */
    INS("DAD", OC_DAD, 0x09),
    /* O4 — PUSH/POP */
    INS("PUSH", OC_PUSH, 0xC5), INS("POP", OC_PUSH, 0xC1),
    /* O5 — JMP/CALL */
    INS("JMP", OC_JMP, 0xC3), INS("CALL", OC_JMP, 0xCD),
    /* O6 — MOV */
    INS("MOV", OC_MOV, 0x40),
    /* O7 — MVI */
    INS("MVI", OC_MVI, 0x06),
    /* O8 — accumulator immediate */
    INS("ADI", OC_ACCI, 0xC6), INS("ACI", OC_ACCI, 0xCE),
    INS("SUI", OC_ACCI, 0xD6), INS("SBI", OC_ACCI, 0xDE),
    INS("ANI", OC_ACCI, 0xE6), INS("XRI", OC_ACCI, 0xEE),
    INS("ORI", OC_ACCI, 0xF6), INS("CPI", OC_ACCI, 0xFE),
    /* O9 — LDAX/STAX */
    INS("LDAX", OC_LDAX, 0x0A), INS("STAX", OC_LDAX, 0x02),
    /* O10 — LHLD/SHLD/LDA/STA */
    INS("LHLD", OC_LHLD, 0x2A), INS("SHLD", OC_LHLD, 0x22),
    INS("LDA", OC_LHLD, 0x3A), INS("STA", OC_LHLD, 0x32),
    /* O11 — accumulator-register ALU */
    INS("ADD", OC_ACCR, 0x80), INS("ADC", OC_ACCR, 0x88),
    INS("SUB", OC_ACCR, 0x90), INS("SBB", OC_ACCR, 0x98),
    INS("ANA", OC_ACCR, 0xA0), INS("XRA", OC_ACCR, 0xA8),
    INS("ORA", OC_ACCR, 0xB0), INS("CMP", OC_ACCR, 0xB8),
    /* O12 — INR/DCR */
    INS("INR", OC_INR, 0x04), INS("DCR", OC_INR, 0x05),
    /* O13 — INX/DCX */
    INS("INX", OC_INX, 0x03), INS("DCX", OC_INX, 0x0B),
    /* O14 — RST */
    INS("RST", OC_RST, 0xC7),
    /* O15 — IN/OUT */
    INS("IN", OC_IN, 0xDB), INS("OUT", OC_IN, 0xD3),

    /* Conditional jumps (O5, base C2 + suffix<<3) */
    INS("JNZ", OC_JMP, 0xC2), INS("JZ", OC_JMP, 0xCA),
    INS("JNC", OC_JMP, 0xD2), INS("JC", OC_JMP, 0xDA),
    INS("JPO", OC_JMP, 0xE2), INS("JPE", OC_JMP, 0xEA),
    INS("JP", OC_JMP, 0xF2), INS("JM", OC_JMP, 0xFA),
    /* Conditional calls (O5, base C4 + suffix<<3) */
    INS("CNZ", OC_JMP, 0xC4), INS("CZ", OC_JMP, 0xCC),
    INS("CNC", OC_JMP, 0xD4), INS("CC", OC_JMP, 0xDC),
    INS("CPO", OC_JMP, 0xE4), INS("CPE", OC_JMP, 0xEC),
    INS("CP", OC_JMP, 0xF4), INS("CM", OC_JMP, 0xFC),
    /* Conditional returns (O1, base C0 + suffix<<3) */
    INS("RNZ", OC_SIMPLE, 0xC0), INS("RZ", OC_SIMPLE, 0xC8),
    INS("RNC", OC_SIMPLE, 0xD0), INS("RC", OC_SIMPLE, 0xD8),
    INS("RPO", OC_SIMPLE, 0xE0), INS("RPE", OC_SIMPLE, 0xE8),
    INS("RP", OC_SIMPLE, 0xF0), INS("RM", OC_SIMPLE, 0xF8),
};

int drasm_reserved_lookup(const char *name, drasm_rwinfo_t *info)
{
    for (unsigned i = 0; i < sizeof(TABLE) / sizeof(TABLE[0]); i++) {
        if (strcmp(name, TABLE[i].name) == 0) {
            info->type = TABLE[i].type;
            info->cat = TABLE[i].cat;
            info->value = TABLE[i].value;
            return 1;
        }
    }
    return 0;
}

int drasm_resolve_reserved(void *ctx, const char *name, uint16_t *out)
{
    (void)ctx;
    drasm_rwinfo_t info;
    if (!drasm_reserved_lookup(name, &info))
        return 0; /* not reserved -> caller treats as a symbol */
    if (info.type == DRW_INSN) { /* mnemonic -> its base opcode byte (§3) */
        *out = info.value;
        return 1;
    }
    if (info.type == DRW_PSEUDO) /* pseudo-op is illegal in an expression */
        return 2;
    /* DRW_REG / DRW_OPER are handled by the evaluator before this hook. */
    return 0;
}
