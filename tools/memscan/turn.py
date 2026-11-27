#!/usr/bin/env python3
"""turn.py: turn the running game's battle camera to a Yaw Offset by writing its memory (ticket 05).

Analysis tool only; nothing here ships in the mod. Runs on the HOST (it opens
/proc/PID/mem): from the VS Code Flatpak, call it as
    flatpak-spawn --host python3 tools/memscan/turn.py CMD

    show        print the view index, mode, zoom, eye, target, up and forward
    yaw DEG     turn the camera DEG degrees about the vertical axis through the
                look-at target, starting from the current Preset View's stock
                direction (so "yaw 0" puts the stock view back), keeping the distance
    spin A B S  turn smoothly from A to B degrees over S seconds (for recording clips)
    look X Z    move the look-at target to (X, Z) in map cells, keeping its height and
                the current eye direction (to frame a map for captures; ticket 13)

It writes the eye in all three slots (+0x00, +0x10, +0x20) so the chase modes have
nothing to chase (docs/camera-code.md: "Writing an eye the game didn't choose can
trap the camera in a chase mode"). The game re-places the eye as soon as the cursor
moves, so turn with the camera at rest and move the cursor with Yaw 0.

Addresses are RVAs from docs/camera-code.md (this build only).
"""

import math
import os
import struct
import sys
import time

EXE = "Tactics Ogre Reborn.exe"
CAM = 0xCE1C30      # camera object
TABLE = 0xCE2EA0    # view table: forward per view, 16 bytes each
UPTAB = 0xCE2ED0    # up per view
CTL = 0xD6ABB0      # view controller: +0x00 current view index


def find_game():
    for p in os.listdir("/proc"):
        if not p.isdigit():
            continue
        try:
            with open(f"/proc/{p}/maps") as f:
                for line in f:
                    if EXE in line:
                        return int(p), int(line.split("-")[0], 16)
        except OSError:
            continue
    sys.exit("turn.py: game not running")


class Mem:
    def __init__(self, pid, base):
        self.f = open(f"/proc/{pid}/mem", "r+b", buffering=0)
        self.base = base

    def read(self, rva, fmt):
        self.f.seek(self.base + rva)
        return struct.unpack("<" + fmt, self.f.read(struct.calcsize("<" + fmt)))

    def write(self, rva, fmt, *vals):
        self.f.seek(self.base + rva)
        self.f.write(struct.pack("<" + fmt, *vals))

    def vec(self, rva):
        return self.read(rva, "3f")

    def setvec(self, rva, v):
        self.write(rva, "3f", *v)


def rot_y(v, deg):
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    x, y, z = v
    return (x * c + z * s, y, -x * s + z * c)


def fmt(v):
    return "(" + ", ".join(f"{x:8.3f}" for x in v) + ")"


def show(m):
    view = m.read(CTL, "i")[0]
    mode = m.read(CAM + 0x18D, "B")[0]
    zoom = m.read(CAM + 0x108, "f")[0]
    dist = m.read(CAM + 0x1B0, "f")[0]
    print(f"view {view}  mode {mode}  zoom {zoom:.3f}  dist {dist:.3f}")
    for name, off in (("eye", 0x00), ("eye>", 0x10), ("eye0", 0x20), ("up", 0x60),
                      ("target", 0x90), ("target>", 0xB0), ("forward", 0x1A0)):
        print(f"  {name:8s} {fmt(m.vec(CAM + off))}")


def yaw(m, deg, quiet=False):
    view = m.read(CTL, "i")[0]
    if view not in (0, 1, 2):
        sys.exit(f"turn.py: unexpected view index {view}")
    fwd0 = m.vec(TABLE + 16 * view)
    up0 = m.vec(UPTAB + 16 * view)
    target = m.vec(CAM + 0x90)
    eye = m.vec(CAM)
    dist = math.dist(eye, target)
    n = math.sqrt(sum(x * x for x in fwd0))
    fwd = rot_y(tuple(x / n for x in fwd0), deg)
    up = rot_y(up0, deg)
    new_eye = tuple(t - f * dist for t, f in zip(target, fwd))
    for off in (0x00, 0x10, 0x20):
        m.setvec(CAM + off, new_eye)
    m.setvec(CAM + 0x60, up)
    m.setvec(CAM + 0x1A0, tuple(x * n for x in fwd))
    if not quiet:
        print(f"view {view}  yaw {deg:g}  dist {dist:.3f}  eye {fmt(new_eye)}")


def spin(m, a, b, secs):
    t0 = time.monotonic()
    while True:
        t = min((time.monotonic() - t0) / secs, 1.0)
        yaw(m, a + (b - a) * t, quiet=True)
        if t >= 1.0:
            break
        time.sleep(1 / 120)
    print(f"spun {a:g} -> {b:g} in {secs:g} s")


def look(m, x, z):
    target = m.vec(CAM + 0x90)
    eye = m.vec(CAM)
    new_target = (x, target[1], z)
    new_eye = tuple(e - t + n for e, t, n in zip(eye, target, new_target))
    for off in (0x90, 0xB0):
        m.setvec(CAM + off, new_target)
    for off in (0x00, 0x10, 0x20):
        m.setvec(CAM + off, new_eye)
    print(f"target {fmt(new_target)}  eye {fmt(new_eye)}")


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("show", "yaw", "spin", "look"):
        sys.exit(__doc__)
    pid, base = find_game()
    m = Mem(pid, base)
    if sys.argv[1] == "show":
        show(m)
    elif sys.argv[1] == "look":
        look(m, float(sys.argv[2]), float(sys.argv[3]))
    elif sys.argv[1] == "yaw":
        yaw(m, float(sys.argv[2]))
    else:
        spin(m, *(float(x) for x in sys.argv[2:5]))


if __name__ == "__main__":
    main()
