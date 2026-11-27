#!/usr/bin/env python3
"""Make a byte pattern for a hook point in the analysis copy (ticket 04).

  python3 -I tools/memscan/mkpattern.py ADDR [NBYTES]

Disassembles NBYTES (default 48, rounded up to whole instructions) from ADDR in
analysis/TOR.unwrapped.exe with objdump, wildcards every call/jmp rel32 and every
RIP-relative displacement (they move when the game is rebuilt), prints the pattern in
mod/src/scan.h syntax, and counts its matches in .text: a usable pattern matches once.
"""
import os
import re
import struct
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../.."))
EXE = os.path.join(ROOT, "analysis/TOR.unwrapped.exe")


def text_section(data):
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    n = struct.unpack_from("<H", data, pe + 6)[0]
    opt = struct.unpack_from("<H", data, pe + 20)[0]
    base = struct.unpack_from("<Q", data, pe + 24 + 24)[0]
    for i in range(n):
        o = pe + 24 + opt + 40 * i
        if data[o:o + 8].rstrip(b"\0") == b".text":
            vs, va, rs, ra = struct.unpack_from("<IIII", data, o + 8)
            return base, va, data[ra:ra + rs]
    raise SystemExit("no .text")


def instructions(addr, nbytes):
    out = subprocess.run(
        ["objdump", "-d", "-M", "intel", f"--start-address={addr:#x}",
         f"--stop-address={addr + nbytes + 16:#x}", EXE],
        capture_output=True, text=True, check=True).stdout
    insns = []
    for line in out.splitlines():
        m = re.match(r"\s*([0-9a-f]+):\t((?:[0-9a-f]{2} )+)\s*\t?(.*)", line)
        if m:
            a = int(m.group(1), 16)
            raw = bytes.fromhex(m.group(2).replace(" ", ""))
            if insns and not m.group(3):  # continuation line of a long instruction
                pa, praw, ptext = insns[-1]
                insns[-1] = (pa, praw + raw, ptext)
            else:
                insns.append((a, raw, m.group(3)))
    return insns


def pattern(addr, nbytes):
    toks, done = [], 0
    for a, raw, text in instructions(addr, nbytes):
        if done >= nbytes:
            break
        mask = [False] * len(raw)
        nxt = a + len(raw)
        if raw[0] in (0xE8, 0xE9) and len(raw) == 5:
            mask[1:5] = [True] * 4
        elif len(raw) >= 6 and raw[0] == 0x0F and 0x80 <= raw[1] <= 0x8F:
            mask[2:6] = [True] * 4
        m = re.search(r"# 0x([0-9a-f]+)", text)
        if "rip+" in text or "rip-" in text:
            target = int(m.group(1), 16)
            disp = struct.pack("<i", target - nxt)
            i = raw.find(disp)
            if i < 0:
                raise SystemExit(f"can't place the displacement in {text!r}")
            mask[i:i + 4] = [True] * 4
        toks += ["??" if w else f"{b:02X}" for b, w in zip(raw, mask)]
        done += len(raw)
    return " ".join(toks)


def count(text, pat):
    toks = pat.split()
    rx = re.compile(b"".join(b"." if t == "??" else re.escape(bytes([int(t, 16)])) for t in toks), re.S)
    return [m.start() for m in rx.finditer(text)]


if __name__ == "__main__":
    addr = int(sys.argv[1], 16)
    n = int(sys.argv[2]) if len(sys.argv) > 2 else 48
    base, va, text = text_section(open(EXE, "rb").read())
    pat = pattern(addr, n)
    hits = count(text, pat)
    print(pat)
    print(f"{len(hits)} match(es) in .text:", ", ".join(hex(base + va + h) for h in hits[:5]))
