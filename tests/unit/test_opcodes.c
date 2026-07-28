/* Unit tests for the reserved-word / opcode table (spec §12). */
#include "drasm/opcodes.h"
#include "test_util.h"

static drasm_rwinfo_t look(const char *n)
{
    drasm_rwinfo_t info;
    info.type = DRW_NONE;
    info.cat = 0;
    info.value = 0;
    drasm_reserved_lookup(n, &info);
    return info;
}

static void test_categories_and_bytes(void)
{
    /* a representative from each category, base byte + category */
    CHECK_EQ_INT(look("NOP").type, DRW_INSN);
    CHECK_EQ_INT(look("NOP").cat, OC_SIMPLE);
    CHECK_EQ_INT(look("NOP").value, 0x00);
    CHECK_EQ_INT(look("HLT").value, 0x76);
    CHECK_EQ_INT(look("LXI").cat, OC_LXI);
    CHECK_EQ_INT(look("LXI").value, 0x01);
    CHECK_EQ_INT(look("DAD").cat, OC_DAD);
    CHECK_EQ_INT(look("PUSH").cat, OC_PUSH);
    CHECK_EQ_INT(look("PUSH").value, 0xC5);
    CHECK_EQ_INT(look("POP").value, 0xC1);
    CHECK_EQ_INT(look("JMP").cat, OC_JMP);
    CHECK_EQ_INT(look("JMP").value, 0xC3);
    CHECK_EQ_INT(look("MOV").cat, OC_MOV);
    CHECK_EQ_INT(look("MOV").value, 0x40);
    CHECK_EQ_INT(look("MVI").cat, OC_MVI);
    CHECK_EQ_INT(look("ADI").cat, OC_ACCI);
    CHECK_EQ_INT(look("ADI").value, 0xC6);
    CHECK_EQ_INT(look("LDAX").cat, OC_LDAX);
    CHECK_EQ_INT(look("STAX").value, 0x02);
    CHECK_EQ_INT(look("LHLD").cat, OC_LHLD);
    CHECK_EQ_INT(look("STA").value, 0x32);
    CHECK_EQ_INT(look("ADD").cat, OC_ACCR);
    CHECK_EQ_INT(look("CMP").value, 0xB8);
    CHECK_EQ_INT(look("INR").cat, OC_INR);
    CHECK_EQ_INT(look("DCR").value, 0x05);
    CHECK_EQ_INT(look("INX").cat, OC_INX);
    CHECK_EQ_INT(look("DCX").value, 0x0B);
    CHECK_EQ_INT(look("RST").cat, OC_RST);
    CHECK_EQ_INT(look("RST").value, 0xC7);
    CHECK_EQ_INT(look("IN").cat, OC_IN);
    CHECK_EQ_INT(look("OUT").value, 0xD3);
}

static void test_conditionals(void)
{
    /* synthesized Jcc/Ccc/Rcc base bytes */
    CHECK_EQ_INT(look("JNZ").value, 0xC2);
    CHECK_EQ_INT(look("JZ").value, 0xCA);
    CHECK_EQ_INT(look("JM").value, 0xFA);
    CHECK_EQ_INT(look("CNZ").value, 0xC4);
    CHECK_EQ_INT(look("CC").value, 0xDC);
    CHECK_EQ_INT(look("CM").value, 0xFC);
    CHECK_EQ_INT(look("RNZ").value, 0xC0);
    CHECK_EQ_INT(look("RZ").value, 0xC8);
    CHECK_EQ_INT(look("RM").value, 0xF8);
    CHECK_EQ_INT(look("JNZ").cat, OC_JMP);
    CHECK_EQ_INT(look("RNZ").cat, OC_SIMPLE); /* returns are O1 */
}

static void test_regs_pseudo_oper(void)
{
    CHECK_EQ_INT(look("A").type, DRW_REG);
    CHECK_EQ_INT(look("A").value, 7);
    CHECK_EQ_INT(look("M").value, 6);
    CHECK_EQ_INT(look("SP").value, 6);
    CHECK_EQ_INT(look("PSW").value, 6);
    CHECK_EQ_INT(look("DB").type, DRW_PSEUDO);
    CHECK_EQ_INT(look("DB").value, PT_DB);
    CHECK_EQ_INT(look("EQU").value, PT_EQU);
    CHECK_EQ_INT(look("ENDIF").value, PT_ENDIF);
    CHECK_EQ_INT(look("AND").type, DRW_OPER);
    CHECK_EQ_INT(look("MOD").type, DRW_OPER);
    /* not reserved */
    CHECK_EQ_INT(look("FOOBAR").type, DRW_NONE);
}

static void test_resolver(void)
{
    uint16_t out = 0xEEEE;
    /* mnemonic in operand context -> base opcode byte (§3) */
    CHECK_EQ_INT(drasm_resolve_reserved(NULL, "MOV", &out), 1);
    CHECK_EQ_INT(out, 0x40);
    CHECK_EQ_INT(drasm_resolve_reserved(NULL, "NOP", &out), 1);
    CHECK_EQ_INT(out, 0x00);
    /* pseudo-op in an expression -> illegal (2) */
    CHECK_EQ_INT(drasm_resolve_reserved(NULL, "DB", &out), 2);
    /* not reserved -> 0 */
    CHECK_EQ_INT(drasm_resolve_reserved(NULL, "FOOBAR", &out), 0);
}

int main(void)
{
    test_categories_and_bytes();
    test_conditionals();
    test_regs_pseudo_oper();
    test_resolver();
    TEST_MAIN_RETURN();
}
