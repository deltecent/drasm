# Known error-line diffs vs real 2.0

Genuine 2.0 `ASM.COM` fixtures (via altairsim) for error behaviors drasm does
**not yet** reproduce byte-for-byte. Kept out of `cases/` so the default suite
stays green; each is documented open work for corpus-hardening (milestone 8).

## Resolved during milestone 7 (now byte-exact, in the passing suite)
- **Register-error flags** — `tests/golden/cases/REGERR.asm`. `LXI A,0`,
  `DAD A`, `PUSH C`, `INX A`, `LDAX H` all flag `R`; `MOV A,SP` / `ADD SP` /
  `INR SP` / `MVI SP,0` are legal (SP=reg 6). Matches 2.0 exactly.
- **Duplicate `:` labels** — `tests/golden/cases/DUPLBL.asm`. 2.0 is
  last-writer-wins with NO `L` error; the value mismatch surfaces as a phase
  error `P` on the earlier occurrence. Fixed in `fill_label` (assembler.c).

## Open: ERRFLAGS (`ERRFLAGS.asm`, `.hex`, `.prn`)

The remaining divergences here are ALL manifestations of one root cause:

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
passing SMOKE/DATA/BIOS path, so it is deferred to milestone 8 by decision.

## Open: micro-diffs (captured probe fixtures kept for reference)

- **EQU redefinition value display** — `DUPLBL-equredef.prn`. Redefining an
  already-`EQU`'d symbol (`BBB EQU 5` then `BBB EQU 6`): 2.0 flags the first `P`
  and prints value `010C` in its address field (origin of `010C` not yet
  understood); drasm prints the evaluated `0005`. Pathological (EQU is meant to
  be write-once); revisit with the phase/value-latch model.
- **`RST` out-of-range byte** — `REGERR-rst9.prn`. `RST 9` (n≥8, flagged `V` by
  both): 2.0 emits opcode byte `5E`, drasm emits `CF` (`0C7h | ((9&7)<<3)`).
  Edge input; derive 2.0's masking during milestone 8.

Not exercised anywhere yet (hard to trigger deterministically in isolation):
`P` alone, `O` (operator/value-stack overflow). Add focused cases in milestone 8.
