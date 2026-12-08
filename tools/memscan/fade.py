#!/usr/bin/env python3
"""fade.py: read or set ticket 67's fade switch in the running game.

Analysis tool only; nothing here ships as a player setting. Runs on the HOST
(it opens /proc/PID/mem): from the VS Code Flatpak, call it as
    flatpak-spawn --host python3 tools/memscan/fade.py [NAME=VALUE ...]

With no argument it prints the fields. Each NAME=VALUE sets one:
    on=0|1          1 walls and houses fade, Figures drawn; 0 the map as before (before/after captures)
    alpha=F         a faded Piece's alpha (0.5)
    figure_alpha=F  a Figure's alpha (0.35)
    seconds=F       how long a Piece takes to fade in or out (0.2)
    figures=0|1     Figures drawn
    one_layer=0|1   only the nearest faded faces drawn
    at_zero=0|1     Pieces fade at 0 degrees too (not the rule: analysis)
    fig_on=N fig_off=N   render flags set and cleared for a Figure (0x80, 0x03; 0x02 in fig_off
                    also sets the unit's own depth compare to "always", fade.c)
    piece_on=N piece_off=N   render flags set and cleared for the faded Pieces (0x80, 0x01)
                    Flags (ticket 73): 0x01 depth writes, 0x02 the depth test, 0x80 blending.
    fig_rgb=R,G,B   a Figure's colour (1,1,1; a tint shows which units are Figures)
    hold=F          degrees of view turn a Piece keeps fading after it last hid (10; 0 none; ticket 76)
    side_caps=0|1   the caps close the faded Pieces' sides too (1; ticket 76)
The rest are written by the mod: frames, Pieces on the map, Pieces fading, those
fading only by the hold, faded triangles drawn and those one_layer left out,
Figures drawn, units, the decisions made (one each time the view changes;
ticket 81), the fading Pieces as bits (the first 64), the last frame's work in
ms and the most since start, the last decision alone in ms and the most, the
first eight Figures' cells. The struct follows the marker TORFC-FADE-SWCH in the
DLL's data (mod/src/fade.c).
"""

import struct
import sys

sys.path.insert(0, __file__.rsplit("/", 1)[0])
import turn  # noqa: E402
import yaw  # noqa: E402

FIELDS = [  # name, struct format
    ("on", "i"), ("alpha", "f"), ("figure_alpha", "f"), ("seconds", "f"), ("figures", "i"), ("one_layer", "i"),
    ("at_zero", "i"), ("fig_on", "I"), ("fig_off", "I"), ("piece_on", "I"), ("piece_off", "I"),
    ("hold", "f"), ("side_caps", "i"),
    ("frames", "I"), ("pieces", "I"), ("fading", "I"), ("held", "I"), ("faded_tris", "I"), ("dropped_tris", "I"),
    ("figures_drawn", "I"), ("units", "I"), ("decisions", "I"), ("fading_set", "2I"), ("ms", "f"), ("ms_max", "f"),
    ("decide_ms", "f"), ("decide_ms_max", "f"),
    ("fig_rgb", "3f"), ("fig_cells", "16i"), ("fig_why", "48f"),
]


def layout():
    off, out = 0, {}
    for name, fmt in FIELDS:
        out[name] = (off, fmt)
        off += struct.calcsize("<" + fmt)
    return out


def main():
    yaw.MARKER = b"TORFC-FADE-SWCH\0"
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
            print(f"{name} = {', '.join(f'{x:.3f}' if isinstance(x, float) else hex(x) if name.endswith(('_on', '_off')) else str(x) for x in v)}")


if __name__ == "__main__":
    main()
