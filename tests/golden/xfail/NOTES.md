# Known error-line diffs vs real 2.0

Genuine 2.0 `ASM.COM` fixtures (via altairsim) for error behaviors drasm does
**not yet** reproduce byte-for-byte. Kept out of `cases/` so the default suite
stays green.

## Resolved during milestone 7 (now byte-exact, in the passing suite)
- **Register-error flags** — `tests/golden/cases/REGERR.asm`. `LXI A,0`,
  `DAD A`, `PUSH C`, `INX A`, `LDAX H` all flag `R`; `MOV A,SP` / `ADD SP` /
  `INR SP` / `MVI SP,0` are legal (SP=reg 6). Matches 2.0 exactly.
- **Duplicate `:` labels** — `tests/golden/cases/DUPLBL.asm`. 2.0 is
  last-writer-wins with NO `L` error; the value mismatch surfaces as a phase
  error `P` on the earlier occurrence. Fixed in `fill_label` (assembler.c).

## Resolved during milestone 8 (now byte-exact, in the passing suite)
- **`RST` out-of-range byte** — `tests/golden/cases/RSTPROBE.asm`. For a valid
  vector `RST 0..7` the byte is `C7H | (n SHL 3)`. For `n >= 8` (flagged `V` by
  both), 2.0 does **not** mask to `C7H | ((n AND 7) SHL 3)`; it emits an
  error-path artifact that is a `MOV r,M`-shaped byte depending only on bits 0
  and 2 of `n`:

  ```
  byte = 056H | ((n AND 1) SHL 3) | ((n AND 4) SHL 3)
  ```

  Derived across `n = 8..17` (56 5E 56 5E 76 7E 76 7E 56 5E — i.e. 56/5E/76/7E,
  the opcodes `MOV D,M`/`MOV E,M`/`MOV M,M`(HLT)/`MOV A,M`). Implemented in the
  `OC_RST` handler (assembler.c) for bug-for-bug fidelity; no well-formed
  program reaches this branch.
- **EQU redefinition value display** — `tests/golden/cases/EQUREDEF.asm`.
  Redefining an already-`EQU`'d symbol (`X EQU 5` then `X EQU 6`) is a phase
  error. 2.0 reports `P` on the earlier line and prints a **fixed constant**
  `010CH` in that line's address field (an internal 2.0 artifact — confirmed
  constant across `ORG` value and operand value by probe); the final
  (last-wins) definition prints its real value. Implemented in `do_equ`
  (assembler.c): a phase-errored EQU line lists `010CH` instead of the computed
  value.

## Resolved during milestone 8 follow-up (now byte-exact, in the passing suite)

- **Read-ahead echo/flush lag (architectural)** — `tests/golden/cases/ERRFLAGS.asm`.
  The listing echo now flushes per physical line (on LF) INDEPENDENTLY of code
  emission, so an operand scan that overruns its own line lags the code onto the
  next listing line, exactly as 2.0's QBUFF model does. Two mechanisms, both
  verified against real `ASM.COM` (see the reverse-engineering probes described
  below):
  1. **LF-driven flush at scanner level.** `drasm_scanner_t` grew an `on_lf`
     hook (scanner.h/.c) fired whenever the scanner consumes an LF — from the
     main loop OR from the expression evaluator reading past its own line.
     `assembler.c` registers `on_lf_cb` (= `list_line`) on the listing pass, so
     LFs consumed mid-operand flush the pending line while the not-yet-emitted
     code lands on the following line. `a_scan` no longer flushes.
  2. **Evaluator stray-LF overrun.** When a prior operand already consumed the
     line's CR (missing comma / missing operand, e.g. `MOV A`, `MVI A`), the next
     operand read's first token is the LF. `expr.c` now flags `E`, abandons the
     value (stays 0), and skips to the next end-of-statement — swallowing the
     whole following source line (so `LXI A,0` after `MOV A` is never assembled;
     its listing line just carries the lagged `MOV` byte `78` and the `E` flag).
     This is why the `MOV A` source byte is `78` (src reg 0), not `79`.
  Confirmed with probes: `MOV A` overruns identically whether the next line is
  `LXI A,0`, `END`, `NOP`, `9+9` (→ still 0, not 18) or a bare symbol (→ `E`, not
  `U`); `MVI A,` (comma present) does NOT overrun.

- **`DB` value-overflow byte** — same `ERRFLAGS.asm` (`DB 100H` → `0C`). A `DB`
  expression item whose value does not fit 8 bits is flagged `D` and emits a
  FIXED artifact byte **`0CH`** — NOT the low byte of the operand. Verified
  constant across `100H..0FFFFH` (incl. `0F0FH`→`0C`, `0FFFFH`→`0C`) on real
  ASM.COM. It is the low byte of the same `010CH` internal constant the EQU-redef
  path prints. Implemented in `do_db` (assembler.c).

## Not yet exercised
`O` (operator/value-stack overflow) is still hard to trigger deterministically in
isolation. `P` alone is now covered by `EQUREDEF.asm`/`DUPLBL.asm`.
