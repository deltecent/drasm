#!/usr/bin/env python3
"""Golden-reference harness: drive the real 2.0 ASM.COM under altairsim.

Given an .asm source, boot the CP/M example machine, assemble it, and read back
the exact .HEX and .PRN bytes the genuine assembler produced. Used to generate
the checked-in fixtures under tests/golden/expected/.

Always works on a COPY of the machine directory (the .dsk has no undo), and
always leaves the guest at an A> prompt before shutting down so the track-
buffered BIOS commits.

Usage:
    python3 harness.py --regen                 # regenerate all expected/ fixtures
    python3 harness.py --regen NAME [NAME...]  # regenerate only these cases
    python3 harness.py --check                 # assert ASM.COM is VER 2.0

See ~/src/altairsim/docs/USING-ALTAIRSIM.md for the driving protocol.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CASES_DIR = os.path.join(HERE, "cases")
EXPECTED_DIR = os.path.join(HERE, "expected")
DEFAULT_MACHINE = os.path.expanduser("~/src/altairsim/examples/cpm")
MACHINE_TOML = "cpm22-buffered.toml"

# Cases whose output differs under the ASM 2.1 patch; --regen21 writes their
# expected/NAME.asm21.{hex,prn} from the patched ASM21.COM. Keep in sync with
# run_golden.py's ASM21_CASES.
ASM21_CASES = ("IFEVEN", "SETFIRST")


class Guest:
    """A booted CP/M guest under altairsim, driven over MCP JSON-RPC/stdio."""

    def __init__(self, machine_src=DEFAULT_MACHINE):
        self._tmp = tempfile.mkdtemp(prefix="drasm-golden-")
        self.work = os.path.join(self._tmp, "work")   # host-bridge sandbox cwd
        machine = os.path.join(self._tmp, "machine")
        os.makedirs(self.work)
        shutil.copytree(machine_src, machine)
        self._toml = os.path.join(machine, MACHINE_TOML)
        self._id = 0
        self._proc = None

    def __enter__(self):
        self._proc = subprocess.Popen(
            ["altairsim", self._toml, "--mcp"],
            cwd=self.work, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.PIPE, text=True, bufsize=1)
        self._rpc("initialize", {"protocolVersion": "2024-11-05",
                                 "capabilities": {},
                                 "clientInfo": {"name": "drasm-harness",
                                                "version": "0"}})
        self.run({"from": 0xFF00, "until": "A>", "timeout_ms": 15000})
        return self

    def __exit__(self, *exc):
        try:
            if self._proc:
                self._proc.stdin.close()
                self._proc.wait(timeout=5)
        except Exception:
            if self._proc:
                self._proc.kill()
        shutil.rmtree(self._tmp, ignore_errors=True)

    def _rpc(self, method, params=None):
        self._id += 1
        msg = {"jsonrpc": "2.0", "id": self._id, "method": method}
        if params is not None:
            msg["params"] = params
        self._proc.stdin.write(json.dumps(msg) + "\n")
        self._proc.stdin.flush()
        line = self._proc.stdout.readline()
        if not line:
            raise RuntimeError("altairsim closed:\n" + self._proc.stderr.read())
        return json.loads(line)

    def run(self, args):
        r = self._rpc("tools/call", {"name": "run", "arguments": args})
        return r.get("result", {}).get("structuredContent", {})

    def cmd(self, line, timeout_ms=10000):
        """Type a CP/M command line and return console output up to the A>."""
        return self.run({"input": line + "\r", "until": "A>",
                         "timeout_ms": timeout_ms}).get("output", "")

    # Files needed to assemble and load: the assembler, the loader, and the
    # host-bridge R/W plus STAT. Everything else on the stock disk is games and
    # dev tools that only consume space.
    _KEEP = {"ASM.COM", "LOAD.COM", "R.COM", "W.COM", "STAT.COM"}

    def free_disk(self):
        """Erase every file that assembly does not need, freeing the ~18k stock
        disk to ~270k. Required before regenerating fixtures for large programs
        (e.g. BYE, REGEN) whose source + .HEX + .PRN do not fit otherwise; the
        genuine ASM reports OUTPUT FILE WRITE ERROR on a full disk. Erasing the
        junk changes no fixture: ASM output depends only on the source, and the
        LOAD output of a contiguous image only on its HEX."""
        import re
        out = self.cmd("STAT *.*", timeout_ms=20000)
        files = set(re.findall(r"A:([A-Z0-9]+\.[A-Z0-9]+)", out))
        for f in sorted(files - self._KEEP):
            self.cmd(f"ERA {f}")

    # Mike Douglas's ASM 2.0 -> 2.1 patch, as (memory-addr, from, to) triples.
    # File offset = addr - 0x100 (a .COM image loads at 0100H). See
    # deramp.com "Patches to ASM 2.0".
    _ASM21_PATCH = (
        (0x1DB2, b"\xC4", b"\x3A"),          # SET bug: CNZ -> LDA (NOP the call)
        (0x1D4F, b"\x1F\xDA", b"\xB4\xC2"),   # IF bug: RAR/JC -> ORA H/JNZ
        (0x0FB7, b"\x30", b"\x31"),           # version byte '0' -> '1'
    )

    def make_asm21(self):
        """Create ASM21.COM on the CP/M disk: a copy of ASM.COM with Mike
        Douglas's three-byte 2.1 patch applied. Round-trips the binary through
        the host bridge (W to host, patch, R back)."""
        self.cmd("W ASM.COM ASM.COM")  # binary copy CP/M -> host
        host = os.path.join(self.work, "ASM.COM")
        with open(host, "rb") as fh:
            img = bytearray(fh.read())
        for addr, old, new in self._ASM21_PATCH:
            off = addr - 0x100
            if img[off:off + len(old)] != old:
                raise RuntimeError(
                    f"ASM.COM patch mismatch at {addr:#06x}: "
                    f"expected {old.hex()} got {img[off:off+len(old)].hex()} "
                    "(is this really VER 2.0?)")
            img[off:off + len(new)] = new
        with open(os.path.join(self.work, "ASM21.COM"), "wb") as fh:
            fh.write(img)
        self.cmd("R ASM21.COM")  # host -> CP/M

    def assemble(self, asm_path, asm_cmd="ASM"):
        """Assemble asm_path under CP/M; return (console, hex_bytes, prn_bytes).

        hex_bytes/prn_bytes are None when the assembler suppressed that output.
        `asm_cmd` selects the assembler (ASM for 2.0, ASM21 for the patched 2.1).
        """
        base = os.path.splitext(os.path.basename(asm_path))[0].upper()[:8]
        cpm_asm = base + ".ASM"
        # Stage a CR/LF copy in the host-bridge sandbox (DR ASM needs CR/LF).
        with open(asm_path, "rb") as fh:
            text = fh.read().decode("latin-1")
        crlf = text.replace("\r\n", "\n").replace("\n", "\r\n")
        with open(os.path.join(self.work, cpm_asm), "w", newline="") as fh:
            fh.write(crlf)

        self.cmd(f"R {cpm_asm}")
        console = self.cmd(f"{asm_cmd} {base}", timeout_ms=60000)
        self.cmd(f"W {base}.HEX {base}.HEX T")
        self.cmd(f"W {base}.PRN {base}.PRN T")

        def read(name):
            p = os.path.join(self.work, name)
            if not os.path.exists(p):
                return None
            with open(p, "rb") as fh:
                return fh.read()

        hex_bytes = read(f"{base}.HEX")
        prn_bytes = read(f"{base}.PRN")
        # Tidy the CP/M disk so a long batch does not fill it.
        self.cmd(f"ERA {base}.*")
        return console, hex_bytes, prn_bytes

    def load(self, hex_path):
        """Run LOAD on hex_path under CP/M; return (console, com_bytes).

        Stages the .HEX in the host-bridge sandbox, reads it onto the CP/M disk,
        runs `LOAD NAME`, and writes the resulting .COM back to the host in
        binary mode. com_bytes is None when LOAD produced no file.
        """
        base = os.path.splitext(os.path.basename(hex_path))[0].upper()[:8]
        cpm_hex = base + ".HEX"
        with open(hex_path, "rb") as fh:
            data = fh.read()
        with open(os.path.join(self.work, cpm_hex), "wb") as fh:
            fh.write(data)

        self.cmd(f"R {cpm_hex}")
        console = self.cmd(f"LOAD {base}", timeout_ms=60000)
        # Write the .COM back to the host in BINARY mode (no trailing T flag).
        self.cmd(f"W {base}.COM {base}.COM")

        com_path = os.path.join(self.work, f"{base}.COM")
        com_bytes = None
        if os.path.exists(com_path):
            with open(com_path, "rb") as fh:
                com_bytes = fh.read()
        self.cmd(f"ERA {base}.*")
        return console, com_bytes


def check_version():
    with Guest() as g:
        # A bare ASM with no source still prints the banner then errors out.
        # Assemble a trivial file instead so we get a clean banner line.
        tmp = os.path.join(g.work, "V.ASM")
        with open(tmp, "w", newline="") as fh:
            fh.write(" END\r\n")
        g.cmd("R V.ASM")
        out = g.cmd("ASM V", timeout_ms=30000)
        g.cmd("ERA V.*")
        print(out.strip())
        if "VER 2.0" not in out:
            print("!! ASM.COM is not VER 2.0", file=sys.stderr)
            return 1
        print("OK: ASM.COM is VER 2.0")
        return 0


def regen(names):
    os.makedirs(EXPECTED_DIR, exist_ok=True)
    cases = sorted(f for f in os.listdir(CASES_DIR) if f.lower().endswith(".asm"))
    if names:
        want = {n.lower() for n in names}
        cases = [c for c in cases
                 if os.path.splitext(c)[0].lower() in want or c.lower() in want]
    if not cases:
        print("no matching cases", file=sys.stderr)
        return 1
    with Guest() as g:
        g.free_disk()  # large cases (BYE, REGEN) do not fit on the stock disk
        for c in cases:
            base = os.path.splitext(c)[0].upper()[:8]
            console, hx, prn = g.assemble(os.path.join(CASES_DIR, c))
            if "VER 2.0" not in console:
                print(f"!! {c}: banner missing/wrong version", file=sys.stderr)
            for ext, data in ((".hex", hx), (".prn", prn)):
                if data is None:
                    continue
                out = os.path.join(EXPECTED_DIR, base + ext)
                with open(out, "wb") as fh:
                    fh.write(data)
                print(f"wrote {os.path.relpath(out, HERE)} ({len(data)} bytes)")
    return 0


def regen21(names):
    """Regenerate expected/NAME.asm21.{hex,prn} from a patched ASM21.COM.

    These are the authoritative ASM 2.1 fixtures: the genuine 2.0 ASM.COM with
    Mike Douglas's three-byte patch applied, never drasm self-output.
    """
    os.makedirs(EXPECTED_DIR, exist_ok=True)
    want = {n.lower() for n in names} if names else None
    cases = []
    for c in sorted(f for f in os.listdir(CASES_DIR) if f.lower().endswith(".asm")):
        base = os.path.splitext(c)[0].upper()
        if base not in ASM21_CASES:
            continue
        if want and base.lower() not in want and c.lower() not in want:
            continue
        cases.append(c)
    if not cases:
        print("no matching ASM21 cases", file=sys.stderr)
        return 1
    with Guest() as g:
        g.free_disk()      # free space before staging the patched assembler
        g.make_asm21()     # create ASM21.COM on the disk
        for c in cases:
            base = os.path.splitext(c)[0].upper()[:8]
            console, hx, prn = g.assemble(os.path.join(CASES_DIR, c),
                                          asm_cmd="ASM21")
            if "VER 2.1" not in console:
                print(f"!! {c}: patched ASM did not report VER 2.1",
                      file=sys.stderr)
            for ext, data in ((".hex", hx), (".prn", prn)):
                if data is None:
                    continue
                out = os.path.join(EXPECTED_DIR, base + ".asm21" + ext)
                with open(out, "wb") as fh:
                    fh.write(data)
                print(f"wrote {os.path.relpath(out, HERE)} ({len(data)} bytes)")
    return 0


def hex_contiguity(hex_bytes):
    """Classify an Intel HEX image for LOAD golden suitability.

    Returns (ok, reason). A .com fixture is only principled when the real
    LOAD.COM's output is fully determined by the input -- that is, when the
    image is a contiguous TPA block. If the HEX leaves a gap between records
    (a DS reservation, or out-of-order/backward records), LOAD fills the gap
    from its *uninitialized* 256-byte MBUFF, so those bytes are stale machine
    RAM, not a function of the input, and differ from any portable loader.
    Such cases are skipped rather than frozen as byte-exact fixtures. A start
    address below the TPA (0100H) is an INVERTED LOAD ADDRESS error under LOAD
    and produces no usable .com.
    """
    data = []  # (addr, bytes)
    for line in hex_bytes.decode("latin-1").splitlines():
        line = line.strip()
        if not line.startswith(":"):
            continue
        raw = bytes.fromhex(line[1:])
        ln, addr = raw[0], (raw[1] << 8) | raw[2]
        if ln == 0:
            break  # end record
        data.append((addr, raw[4:4 + ln]))
    if not data:
        return False, "empty (no data records)"
    lo = min(a for a, d in data)
    hi = max(a + len(d) for a, d in data)
    if lo < 0x0100:
        return False, f"start {lo:#06x} below TPA (INVERTED under LOAD)"
    covered = set()
    for a, d in data:
        covered.update(range(a, a + len(d)))
    gaps = [x for x in range(lo, hi) if x not in covered]
    if gaps:
        return False, (f"gap at {gaps[0]:#06x} "
                       "(real LOAD fills gaps from uninitialized MBUFF)")
    addrs = [a for a, d in data]
    if addrs != sorted(addrs):
        return False, "records out of order (stale-buffer output)"
    return True, "contiguous TPA image"


def check_load():
    with Guest() as g:
        out = g.cmd("DIR LOAD.COM")
        print(out.strip())
        if "LOAD" not in out or "NO FILE" in out.upper():
            print("!! LOAD.COM is not present on the disk", file=sys.stderr)
            return 1
        print("OK: LOAD.COM is present")
        return 0


def regen_load(names):
    """Regenerate expected/*.com by running the real LOAD.COM on every
    expected/*.hex fixture (the HEX the golden ASM already produced)."""
    os.makedirs(EXPECTED_DIR, exist_ok=True)
    bases = sorted(os.path.splitext(f)[0] for f in os.listdir(EXPECTED_DIR)
                   if f.lower().endswith(".hex"))
    if names:
        want = {n.lower() for n in names}
        bases = [b for b in bases if b.lower() in want]
    if not bases:
        print("no matching .hex fixtures", file=sys.stderr)
        return 1
    with Guest() as g:
        g.free_disk()  # keep parity with regen(); harmless for small images
        for base in bases:
            hex_path = os.path.join(EXPECTED_DIR, base + ".hex")
            with open(hex_path, "rb") as fh:
                ok, reason = hex_contiguity(fh.read())
            if not ok:
                print(f"skip {base}: {reason}")
                continue
            console, com = g.load(hex_path)
            if com is None:
                print(f"!! {base}: LOAD produced no .COM\n{console}",
                      file=sys.stderr)
                continue
            out = os.path.join(EXPECTED_DIR, base + ".com")
            with open(out, "wb") as fh:
                fh.write(com)
            print(f"wrote {os.path.relpath(out, HERE)} ({len(com)} bytes)")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--regen", action="store_true",
                    help="regenerate expected/ fixtures from ASM.COM")
    ap.add_argument("--regen21", action="store_true",
                    help="regenerate expected/*.asm21.* from patched ASM21.COM")
    ap.add_argument("--check", action="store_true",
                    help="verify the disk's ASM.COM is VER 2.0")
    ap.add_argument("--regen-load", dest="regen_load", action="store_true",
                    help="regenerate expected/*.com from the real LOAD.COM")
    ap.add_argument("--check-load", dest="check_load", action="store_true",
                    help="verify LOAD.COM is present on the disk")
    ap.add_argument("names", nargs="*", help="case names to regenerate")
    args = ap.parse_args()
    if args.check:
        return check_version()
    if args.check_load:
        return check_load()
    if args.regen:
        return regen(args.names)
    if args.regen21:
        return regen21(args.names)
    if args.regen_load:
        return regen_load(args.names)
    ap.print_help()
    return 0


if __name__ == "__main__":
    sys.exit(main())
