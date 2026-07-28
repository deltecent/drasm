/* expr.h — expression evaluator for drasm (spec §13, mirrors DRI AS5OPER).
 *
 * A two-stack shunting-yard evaluator over the scanner's token stream. It
 * evaluates a SINGLE operand — up to the next terminator (',', CR, '!', or
 * end-of-source) — and reports which terminator stopped it, so the caller can
 * loop over comma-separated operand lists (DB/DW/MVI reg,val, ...).
 *
 * Operator priorities and 16-bit modular arithmetic reproduce AS5OPER exactly:
 *   * / MOD SHL SHR = 80,  binary + - and unary - = 70,  NOT = 60,
 *   AND = 50,  OR XOR = 40,  '(' = 20,  ')' = 30,  terminators = 10.
 * The stack discipline is "pop-and-apply while top priority >= incoming".
 *
 * Simple operands: numbers, 1–2 char string constants, registers (A B C D E H
 * L M SP PSW), '$' (current PC), and symbols. A 2-char string 'AB' evaluates to
 * ('B'<<8)|'A' — first char in the LOW byte — following the source (§13); this
 * contradicts the manual and is covered by a golden test.
 */
#ifndef DRASM_EXPR_H
#define DRASM_EXPR_H

#include <stdint.h>

#include "drasm/scanner.h"
#include "drasm/symbols.h"

typedef struct {
    uint16_t value;           /* the 16-bit result (mod 65536) */
    char     err;             /* first error flag ('E','V','O','U'...) or 0 */
    unsigned char terminator; /* ',', 0x0D (CR), '!', or 0 at end-of-source */
    int      undefined;       /* non-zero if an undefined symbol was referenced */
    int      empty;           /* non-zero if no operand was present at all */
} drasm_eval_result_t;

/* Optional hook to resolve an identifier that is neither an operator word nor a
 * register — used so opcode mnemonics evaluate to their opcode byte. Returns:
 *   0 -> not recognized (caller treats `name` as a symbol),
 *   1 -> recognized, *out holds the value,
 *   2 -> recognized but illegal in an expression (evaluator raises 'E').
 * May be NULL. */
typedef int (*drasm_word_resolver_t)(void *ctx, const char *name, uint16_t *out);

/* Evaluate one operand from `s`, resolving symbols via `syms` and '$' as `pc`.
 * `resolve_word`/`ctx` may be NULL. Returns out->err (0 on success). */
char drasm_eval(drasm_scanner_t *s, drasm_symtab_t *syms, uint16_t pc,
                drasm_word_resolver_t resolve_word, void *ctx,
                drasm_eval_result_t *out);

/* Like drasm_eval, but uses `*first` as the already-scanned first token before
 * pulling further tokens from `s` (mirrors AS5OPER's OPAND, which is entered
 * with the leading operand token already in hand — e.g. DB item scanning). */
char drasm_eval_prefetched(drasm_scanner_t *s, drasm_symtab_t *syms, uint16_t pc,
                           drasm_word_resolver_t resolve_word, void *ctx,
                           const drasm_token_t *first, drasm_eval_result_t *out);

#endif /* DRASM_EXPR_H */
