#!/usr/bin/env python3
"""Run the built `drasm` binary over the golden corpus and byte-diff its
.HEX/.PRN against the checked-in fixtures generated from 2.0 ASM.COM.

Usage:
    python3 run_golden.py ./build/drasm [NAME ...]

Exits non-zero if any case mismatches. Does not require the emulator — it only
runs `drasm` and compares against tests/golden/expected/.
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CASES_DIR = os.path.join(HERE, "cases")
EXPECTED_DIR = os.path.join(HERE, "expected")

# Cases whose output differs between ASM 2.0 (default) and ASM 2.1 (--asm21).
# Each is run twice: default vs expected/NAME.{hex,prn}, and with --asm21 vs
# expected/NAME.asm21.{hex,prn}. The 2.1 fixtures come from a genuinely patched
# ASM21.COM (see harness.py --regen21), never from drasm self-output.
ASM21_CASES = {"IFEVEN", "SETFIRST"}


def show_diff(label, want, got):
    print(f"    {label}: MISMATCH (expected {len(want)} bytes, got {len(got)})")
    for i in range(min(len(want), len(got))):
        if want[i] != got[i]:
            print(f"      first diff at byte {i}: "
                  f"expected {want[i]:#04x} got {got[i]:#04x}")
            lo = max(0, i - 8)
            print(f"      expected: {want[lo:i+8]!r}")
            print(f"      got:      {got[lo:i+8]!r}")
            break


def run_mode(drasm, case, tmp, extra_args, suffix):
    """Run one mode of a case and byte-diff against expected/NAME<suffix>.{hex,prn}.

    `suffix` is "" for default (2.0) mode or ".asm21" for the --asm21 fixtures.
    Returns (ok, checked) — checked is False when no fixture exists for the mode.
    """
    base = os.path.splitext(case)[0]
    src = os.path.join(tmp, base + ".ASM")
    # Stage a CR/LF copy so drasm sees the same bytes the emulator did.
    # Operate on raw bytes throughout: high-bit bytes in comments (e.g. UTF-8)
    # must pass through untouched, exactly as the real ASM.COM echoes them.
    with open(os.path.join(CASES_DIR, case), "rb") as fh:
        data = fh.read()
    crlf = data.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
    with open(src, "wb") as fh:
        fh.write(crlf)

    subprocess.run([drasm, *extra_args, src], cwd=tmp, check=False,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    ok = True
    checked = False
    for ext in (".HEX", ".PRN"):
        exp_path = os.path.join(EXPECTED_DIR, base.upper() + suffix + ext.lower())
        if not os.path.exists(exp_path):
            continue  # this case does not have a fixture for this stream/mode
        checked = True
        got_path = os.path.join(tmp, base + ext)
        with open(exp_path, "rb") as fh:
            want = fh.read()
        got = b""
        if os.path.exists(got_path):
            with open(got_path, "rb") as fh:
                got = fh.read()
        if want != got:
            show_diff(suffix + ext, want, got)
            ok = False
    return ok, checked


def run_case(drasm, case, tmp):
    base = os.path.splitext(case)[0]
    ok, _ = run_mode(drasm, case, tmp, [], "")
    if base.upper() in ASM21_CASES:
        ok21, checked21 = run_mode(drasm, case, tmp, ["--asm21"], ".asm21")
        if not checked21:
            print(f"    WARNING: {base} has no .asm21 fixture — 2.1 mode unchecked")
        ok = ok and ok21
    return ok


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    drasm = os.path.abspath(sys.argv[1])
    if not os.path.exists(drasm):
        print(f"drasm binary not found: {drasm}", file=sys.stderr)
        return 2
    names = {n.lower() for n in sys.argv[2:]}
    cases = sorted(f for f in os.listdir(CASES_DIR) if f.lower().endswith(".asm"))
    if names:
        cases = [c for c in cases
                 if os.path.splitext(c)[0].lower() in names or c.lower() in names]

    passed = failed = 0
    with tempfile.TemporaryDirectory(prefix="drasm-run-") as tmp:
        for c in cases:
            if run_case(drasm, c, tmp):
                print(f"PASS {c}")
                passed += 1
            else:
                print(f"FAIL {c}")
                failed += 1
    print(f"\n{passed} passed, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
