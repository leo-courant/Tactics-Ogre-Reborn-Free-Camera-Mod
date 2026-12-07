#!/usr/bin/env python3
"""tilt.py: read or set the mod's Tilt in the running game (ticket 65).

Analysis tool only; nothing here ships in the mod. Runs on the HOST (it opens
/proc/PID/mem): from the VS Code Flatpak, call it as
    flatpak-spawn --host python3 tools/memscan/tilt.py [DEG]

With no argument it prints the Tilt; with DEG (30 to 45) it sets it at once, as
tilting with the stick would. The Tilt is the float right after the 16-byte
marker TORFC-TILT-DEGS in the mod DLL's data (mod/src/yaw.c), found as yaw.py
finds the Yaw Offset. It only shows in the Default View, and Reset Camera's
eased tilt overwrites it for 0.3 s, so set it with the view at rest.
"""

import struct
import sys

sys.path.insert(0, __file__.rsplit("/", 1)[0])
import turn  # noqa: E402
import yaw  # noqa: E402


def main():
    yaw.MARKER = b"TORFC-TILT-DEGS\0"
    pid, _ = turn.find_game()
    addr = yaw.find_offset(pid)
    with open(f"/proc/{pid}/mem", "r+b", buffering=0) as mem:
        if len(sys.argv) > 1:
            deg = min(45.0, max(30.0, float(sys.argv[1])))
            mem.seek(addr)
            mem.write(struct.pack("<f", deg))
        mem.seek(addr)
        print(f"tilt {struct.unpack('<f', mem.read(4))[0]:.2f} degrees")


if __name__ == "__main__":
    main()
