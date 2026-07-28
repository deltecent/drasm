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

    def assemble(self, asm_path):
        """Assemble asm_path under CP/M; return (console, hex_bytes, prn_bytes).

        hex_bytes/prn_bytes are None when the assembler suppressed that output.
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
        console = self.cmd(f"ASM {base}", timeout_ms=60000)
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


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--regen", action="store_true",
                    help="regenerate expected/ fixtures from ASM.COM")
    ap.add_argument("--check", action="store_true",
                    help="verify the disk's ASM.COM is VER 2.0")
    ap.add_argument("names", nargs="*", help="case names to regenerate")
    args = ap.parse_args()
    if args.check:
        return check_version()
    if args.regen:
        return regen(args.names)
    ap.print_help()
    return 0


if __name__ == "__main__":
    sys.exit(main())
