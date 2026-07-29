/* assembler.h — two-pass driver and code generation (spec §12/§14, AS6MAIN).
 *
 * Drives the full assembly: pass 0 defines every symbol and sizes the code
 * (no output), pass 1 regenerates and reports phase errors while emitting the
 * machine-code bytes through the caller's emit callback. The location counter
 * (ASPC), fill address (FPC) and END start address (EPC) are reset at the start
 * of each pass exactly as the original RESTART loop does; the symbol table
 * persists across both passes.
 *
 * This module owns statement parsing (label / operation / operand fields),
 * every pseudo-op (ORG/END/EQU/SET/IF/ENDIF/DB/DW/DS), and every opcode
 * category O1..O15, reproducing the register masking and error flags of the
 * AS6MAIN handlers. HEX/PRN formatting live in separate modules and consume the
 * emitted byte stream (milestones 5/6).
 */
#ifndef DRASM_ASSEMBLER_H
#define DRASM_ASSEMBLER_H

#include <stddef.h>
#include <stdint.h>

#include "drasm/prnout.h"
#include "drasm/symbols.h"

/* Called for each generated code byte during the OUTPUT pass (pass 1) only.
 * `addr` is the byte's load address (the fill PC before it advances). */
typedef void (*drasm_emit_fn)(void *ctx, uint16_t addr, uint8_t byte);

typedef struct {
    unsigned errors;     /* number of source lines that raised an error (pass 1) */
    uint16_t start_addr; /* EPC: the END expression value (default 0x0000) */
    uint16_t next_addr;  /* fill PC after pass 1 — the next free address */
    int      overflow;   /* non-zero if the symbol table overflowed (fatal) */
} drasm_asm_result_t;

/* Optional behavioral toggles. A NULL pointer (or a zeroed struct) selects the
 * default faithful ASM 2.0 behavior — including its IF and SET bugs. */
typedef struct {
    int asm21;           /* apply Mike Douglas's ASM 2.1 IF/SET bug fixes */
} drasm_asmopts_t;

/* Assemble `src` (len bytes). Emitted bytes are delivered to `emit`/`emit_ctx`
 * (either may be NULL to discard output — useful for syntax-only runs). If `lw`
 * is non-NULL, a byte-exact .PRN listing is written to it during pass 1 (the
 * caller must drasm_list_init it first). If `syms` is non-NULL it is used and
 * left populated for inspection (caller frees with drasm_symtab_free); otherwise
 * an internal table is used and freed. Fills *result. `opts` may be NULL for
 * default ASM 2.0 behavior. Returns 0 on success, non-zero on a fatal
 * condition. */
int drasm_assemble(const void *src, size_t len,
                   drasm_emit_fn emit, void *emit_ctx,
                   drasm_listwriter_t *lw,
                   drasm_symtab_t *syms,
                   drasm_asm_result_t *result,
                   const drasm_asmopts_t *opts);

#endif /* DRASM_ASSEMBLER_H */
