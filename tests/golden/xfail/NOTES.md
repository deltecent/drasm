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

## Open (deferred by decision): ERRFLAGS read-ahead echo/flush lag

`ERRFLAGS.asm`, `.hex`, `.prn`. The remaining divergences here are ALL
manifestations of one root cause:

**Read-ahead echo/flush lag (architectural).** When a statement's operand scan
runs past its own source line (e.g. `MOV A` with a missing source operand, so the
evaluator keeps scanning into the next line), 2.0 flushes the *source echo* at
end-of-line but commits the *code bytes* only when the statement finally
completes — so the code lands in the **next** listing line's address/code columns,
and the read-ahead consumes tokens from the following line. Observed effects in
ERRFLAGS, all traceable to this:
  - `MOV A` line shows the `C` flag but blank addr/code; its byte `78` appears on
    the following `LXI A,0` line (which itself is a clean `R`, cf. REGERR — the
    `E` seen there is the displaced remnant, not a register-semantic difference).
  - `MOV A` source byte is `78` (source reg read as 0 from the overrun) vs drasm's
    `79`.

drasm's milestone-6 listing reconstructs the echo from source offsets and flushes
echo+code together at LF, so it merges the two source lines and shows code on the
wrong line. Reproducing 2.0 needs DRI's char-level QBUFF model: echo streamed
per-char, flushed on CR/LF independently of code generation. This touches the
passing SMOKE/DATA/BIOS path, so it is **deferred** by user decision (milestone
8) as its own focused effort rather than risk the green corpus.

## Not yet exercised
`O` (operator/value-stack overflow) is still hard to trigger deterministically in
isolation. `P` alone is now covered by `EQUREDEF.asm`/`DUPLBL.asm`.
