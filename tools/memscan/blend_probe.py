#!/usr/bin/env python3
"""blend_probe.py: drive ticket 66's see-through probe in the running game.

Analysis tool only; nothing here ships as a player setting. Runs on the HOST
(it opens /proc/PID/mem): from the VS Code Flatpak, call it as
    flatpak-spawn --host python3 tools/memscan/blend_probe.py [NAME=VALUE ...]

With no argument it prints the probe's fields. Each NAME=VALUE sets one:
    on=0|1|2|3    0 off; 1 the window's faces see-through, drawn after the rest;
                  2 left out (a hole); 3 drawn after the rest, unchanged
    alpha=F       Color.w for them (command 0x39); 1 records no Color
    flags_on=N    render flags set for them (pushed and popped), e.g. 0x80
    flags_off=N   render flags cleared for them
    mode=N        command 0x18's mode for them, -1 none (4 is put back after)
    va=a,b,c,d    vb=a,b,c,d   its two vec4
    depth=N       command 0x1b for them, -1 none (7 is put back after)
    radius=F rise=F    the window: faces within radius of the line from the
                  centre toward the eye, reaching rise above the centre
    point=x,y,z   use_point=0|1   the centre; else the battle camera's target
    all=0|1       every face of the map, no window
The struct follows the marker TORFC-BLEND-PRB in the DLL's data (mod/src/blend_probe.c).
"""

import struct
import sys

sys.path.insert(0, __file__.rsplit("/", 1)[0])
import turn  # noqa: E402
import yaw  # noqa: E402

FIELDS = [  # name, struct format
    ("on", "i"), ("alpha", "f"), ("flags_on", "I"), ("flags_off", "I"), ("mode", "i"),
    ("va", "4f"), ("vb", "4f"), ("depth", "i"), ("radius", "f"), ("rise", "f"),
    ("use_point", "i"), ("point", "3f"), ("all", "i"), ("frames", "I"), ("faces", "I"),
    ("centre", "3f"), ("to_eye", "3f"),
]


def layout():
    off, out = 0, {}
    for name, fmt in FIELDS:
        out[name] = (off, fmt)
        off += struct.calcsize("<" + fmt)
    return out


def main():
    yaw.MARKER = b"TORFC-BLEND-PRB\0"
    pid, _ = turn.find_game()
    base = yaw.find_offset(pid)
    lay = layout()
    with open(f"/proc/{pid}/mem", "r+b", buffering=0) as mem:
        for arg in sys.argv[1:]:
            name, val = arg.split("=", 1)
            off, fmt = lay[name]
            vals = [float(v) if "f" in fmt else int(v, 0) for v in val.split(",")]
            mem.seek(base + off)
            mem.write(struct.pack("<" + fmt, *vals))
        for name, (off, fmt) in lay.items():
            mem.seek(base + off)
            v = struct.unpack("<" + fmt, mem.read(struct.calcsize("<" + fmt)))
            print(f"{name} = {', '.join(f'{x:.3f}' if isinstance(x, float) else hex(x) if 'flags' in name else str(x) for x in v)}")


if __name__ == "__main__":
    main()
