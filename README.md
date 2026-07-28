# drasm

A native macOS/Linux reimplementation of the Digital Research CP/M `ASM`
assembler (VER 2.0-compatible): 8080 assembly source → Intel HEX + `.PRN`
listing, aiming for **byte-for-byte identical** output to the real `ASM.COM`.

## Build

```sh
cmake -B build && cmake --build build     # -> build/drasm
# or:
make                                        # -> build-make/drasm
```

## Usage

```sh
drasm SOURCE[.asm] [-o OUT.hex] [-l OUT.prn | --list-console]
                   [--no-hex] [--no-list] [--syntax-only]
drasm NAME[.pbz]     # CP/M param form; drive letters ignored, Z suppresses,
                     # p3=X sends the listing to the console
```

By default `drasm foo.asm` writes `foo.HEX` and `foo.PRN` beside the source.

## Testing

- **Unit** (C): `ctest --test-dir build`
- **Golden** (byte-exact vs real 2.0 `ASM.COM`):
  ```sh
  python3 tests/golden/run_golden.py ./build/drasm
  ```
  Fixtures in `tests/golden/expected/` are generated from the genuine assembler
  running under [altairsim](https://github.com/deltecent/altairsim):
  ```sh
  python3 tests/golden/harness.py --check    # confirm ASM.COM is VER 2.0
  python3 tests/golden/harness.py --regen    # regenerate all fixtures
  ```

## Documents

- `ASSEMBLER-SPEC.md` — the full behavioral specification (derived from the DRI
  ASM 1.4 source and the CP/M Reference Manual Ch. 4, corrected against 2.0
  golden output). **The build target.**
- `SC-CPM.pdf` — CP/M Reference Manual (Ch. 4 is the assembler).
- Build plan: `~/.claude/plans/lucky-munching-sunbeam.md`.
