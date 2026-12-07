#!/usr/bin/env python3
"""yaw.py: read or set the mod's Yaw Offset in the running game (ticket 64).

Analysis tool only; nothing here ships in the mod. Runs on the HOST (it opens
/proc/PID/mem): from the VS Code Flatpak, call it as
    flatpak-spawn --host python3 tools/memscan/yaw.py [DEG]

With no argument it prints the Yaw Offset; with DEG it sets it at once, as a
Free Turn would. The offset is the float right after the 16-byte marker
TORFC-YAW-OFFST in the mod DLL's data (mod/src/yaw.c), found by scanning the
writable memory after each dinput8.dll mapping. Setting it during one of the
mod's eased turns is overwritten by that turn's next frame, so set it with the
view at rest.
"""

import struct
import sys

sys.path.insert(0, __file__.rsplit("/", 1)[0])
import turn  # noqa: E402

MARKER = b"TORFC-YAW-OFFST\0"


def find_offset(pid):
    # Wine maps the DLL's header from the file and its sections as anonymous
    # memory right after it, so look at the writable mappings within 16 MB
    # after each dinput8.dll header.
    maps, dlls = [], []
    with open(f"/proc/{pid}/maps") as f:
        for line in f:
            parts = line.split(None, 5)
            lo, hi = (int(x, 16) for x in parts[0].split("-"))
            maps.append((lo, hi, parts[1]))
            if len(parts) == 6 and parts[5].strip().lower().endswith("dinput8.dll"):
                dlls.append(lo)
    regions = [(lo, hi) for lo, hi, perm in maps if "rw" in perm and any(0 <= lo - d < 1 << 24 for d in dlls)]
    with open(f"/proc/{pid}/mem", "rb", buffering=0) as mem:
        for lo, hi in regions:
            mem.seek(lo)
            data = mem.read(hi - lo)
            i = data.find(MARKER)
            if i >= 0:
                return lo + i + len(MARKER)
    sys.exit("yaw.py: marker not found (is the mod loaded?)")


def main():
    pid, _ = turn.find_game()
    addr = find_offset(pid)
    with open(f"/proc/{pid}/mem", "r+b", buffering=0) as mem:
        if len(sys.argv) > 1:
            deg = float(sys.argv[1]) % 360.0
            mem.seek(addr)
            mem.write(struct.pack("<f", deg))
        mem.seek(addr)
        print(f"yaw offset {struct.unpack('<f', mem.read(4))[0]:.2f} degrees")


if __name__ == "__main__":
    main()
