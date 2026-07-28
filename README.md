# drasm

A native macOS/Linux reimplementation of the Digital Research CP/M `ASM`
assembler (VER 2.0-compatible): 8080 assembly source → Intel HEX + `.PRN`
listing, aiming for **byte-for-byte identical** output to the real `ASM.COM`.

## Build

```sh
cmake -B build && cmake --build build     # -> build/asm
# or:
make                                        # -> build-make/asm
```

## Usage

```sh
asm SOURCE[.asm] [-o OUT.hex] [-l OUT.prn | --list-console]
                 [--no-hex] [--no-list] [--syntax-only]
asm NAME[.pbz]     # CP/M param form; drive letters ignored, Z suppresses,
                   # p3=X sends the listing to the console
```

By default `asm foo.asm` writes `foo.HEX` and `foo.PRN` beside the source.

## Testing

- **Unit** (C): `ctest --test-dir build`
- **Golden** (byte-exact vs real 2.0 `ASM.COM`):
  ```sh
  python3 tests/golden/run_golden.py ./build/asm
  ```
  Fixtures in `tests/golden/expected/` are generated from the genuine assembler
  running under [altairsim](https://github.com/deltecent/altairsim):
  ```sh
  python3 tests/golden/harness.py --check    # confirm ASM.COM is VER 2.0
  python3 tests/golden/harness.py --regen    # regenerate all fixtures
  ```

## Documents

- `docs/asm-manual.pdf` — the **ASM User's Guide** (also `docs/asm-manual.md`).
  A faithful ASM 2.0 user manual; the one documented difference from CP/M ASM 2.0
  is invocation on a modern host. Rebuild with `sh tools/build-docs.sh` (needs
  pandoc + a Chromium browser; `pip3 install reportlab pypdf` adds page numbers).
- `ASSEMBLER-SPEC.md` — the full behavioral specification (derived from the DRI
  ASM 1.4 source and the CP/M Reference Manual Ch. 4, corrected against 2.0
  golden output). **The build target.**
- `SC-CPM.pdf` — CP/M Reference Manual (Ch. 4 is the assembler).
- Build plan: `~/.claude/plans/lucky-munching-sunbeam.md`.
