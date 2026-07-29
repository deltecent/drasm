# drasm

A native macOS/Linux reimplementation of the Digital Research CP/M `ASM`
assembler and `LOAD` utility (VER 2.0-compatible): 8080 assembly source → Intel
HEX + `.PRN` listing, and Intel HEX → executable `.COM`, aiming for
**byte-for-byte identical** output to the real `ASM.COM` and `LOAD.COM`.

## Build

```sh
cmake -B build && cmake --build build     # -> build/asm, build/load
# or:
make                                        # -> build-make/asm, build-make/load
```

## Usage

```sh
asm SOURCE[.asm] [-o OUT.hex] [-l OUT.prn | --list-console]
                 [--no-hex] [--no-list] [--syntax-only] [--asm21]
asm NAME[.pbz]     # CP/M param form; drive letters ignored, Z suppresses,
                   # p3=X sends the listing to the console
```

By default `asm foo.asm` writes `foo.HEX` and `foo.PRN` beside the source.

### ASM 2.1 mode (`--asm21`)

By default `asm` faithfully reproduces genuine ASM 2.0 — **including its two
known bugs**. `--asm21` applies Mike Douglas's 2018 patch that fixes them
(and reports `VER 2.1` in the banner):

- **IF** — 2.0 tests only bit 0 of the condition, so an even nonzero value like
  `IF 2` is treated as false. `--asm21` does a full 16-bit nonzero test, as the
  manual describes.
- **SET** — 2.0 leaves the value 0 the first time a symbol is defined with `SET`
  (later definitions are fine), which can cause phase errors. `--asm21`
  evaluates the first `SET` correctly.

The default (2.0) behavior is unchanged, so existing HEX/PRN output stays
byte-for-byte identical to the real assembler.

`load` turns the assembler's HEX output into a runnable `.COM` file — the second
half of the CP/M toolchain:

```sh
load NAME                # reads NAME.HEX, writes NAME.COM
load INPUT[.hex] [-o OUT.com]
```

So `asm SORT` then `load SORT` produces `SORT.COM`. The `.COM` image begins at
`0100H` (the TPA) and is padded to a 128-byte boundary; on success `load` prints
LOAD's FIRST/LAST ADDRESS, BYTES READ, and RECORDS WRITTEN statistics.

## Testing

- **Unit** (C): `ctest --test-dir build`
- **Golden** (byte-exact vs real 2.0 `ASM.COM` / `LOAD.COM`):
  ```sh
  python3 tests/golden/run_golden.py ./build/asm        # .HEX/.PRN vs ASM.COM
  python3 tests/golden/run_golden_load.py ./build/load  # .COM vs LOAD.COM
  ```
  Fixtures in `tests/golden/expected/` are generated from the genuine tools
  running under [altairsim](https://github.com/deltecent/altairsim):
  ```sh
  python3 tests/golden/harness.py --check       # confirm ASM.COM is VER 2.0
  python3 tests/golden/harness.py --regen       # regenerate .HEX/.PRN fixtures
  python3 tests/golden/harness.py --regen21     # 2.1 fixtures from patched ASM21.COM
  python3 tests/golden/harness.py --check-load  # confirm LOAD.COM is present
  python3 tests/golden/harness.py --regen-load  # regenerate .COM fixtures
  ```
  The `.com` corpus covers **contiguous** images only. Verified against the real
  LOAD.COM under altairsim, drasm's `.COM` is byte-exact for every contiguous
  program; the sole divergence is gap bytes (from a mid-image `DS` or
  out-of-order records), which the original loader left as uninitialized buffer
  RAM and drasm deterministically zero-fills. `--regen-load` skips gapped and
  below-TPA images (see `hex_contiguity()` in `harness.py`).

## Documents

- `docs/asm-manual.pdf` — the **ASM User's Guide** (also `docs/asm-manual.md`).
  A faithful ASM 2.0 user manual; the one documented difference from CP/M ASM 2.0
  is invocation on a modern host. Rebuild with `sh tools/build-docs.sh` (needs
  pandoc + a Chromium browser; `pip3 install reportlab pypdf` adds page numbers).
- `docs/load-manual.md` — the **LOAD Utility User's Guide** (same house style;
  the one documented difference from CP/M LOAD is invocation on a modern host).
  Build the PDF with `sh tools/build-docs.sh load-manual`.
- `ASSEMBLER-SPEC.md` — the full behavioral specification (derived from the DRI
  ASM 1.4 source and the CP/M Reference Manual Ch. 4, corrected against 2.0
  golden output). **The build target.**
- `SC-CPM.pdf` — CP/M Reference Manual (Ch. 4 is the assembler).
- Build plan: `~/.claude/plans/lucky-munching-sunbeam.md`.
