#!/usr/bin/env python3
"""hs.py: switch the mod's Hidden Sides off and on in the running game (ticket 13).

Analysis tool only, for before/after captures in one session; players have no
such switch. Runs on the HOST (it opens /proc/PID/mem): from the VS Code Flatpak,
    flatpak-spawn --host python3 tools/memscan/hs.py on|off|show

The switch's address is in the mod's log (tor-free-camera.log in the game folder),
on the "hidden sides: ... hooked" line.
"""
import os
import re
import struct
import sys

GAME = os.path.expanduser('~/.local/share/Steam/steamapps/common/Tactics Ogre Reborn')
EXE = 'Tactics Ogre Reborn.exe'


def find_game():
    for p in os.listdir('/proc'):
        if p.isdigit():
            try:
                with open(f'/proc/{p}/maps') as f:
                    if EXE in f.read():
                        return int(p)
            except OSError:
                pass
    sys.exit('hs.py: game not running')


def main():
    if len(sys.argv) != 2 or sys.argv[1] not in ('on', 'off', 'show'):
        sys.exit(__doc__)
    log = open(os.path.join(GAME, 'tor-free-camera.log'), encoding='utf-8', errors='replace').read()
    m = re.search(r'switch at ([0-9A-Fa-fx]+)', log)
    if not m:
        sys.exit('hs.py: no switch in the mod log (is the mod installed, and in a Battle yet?)')
    addr = int(m.group(1), 16)
    with open(f'/proc/{find_game()}/mem', 'r+b', buffering=0) as mem:
        mem.seek(addr - 16)
        if mem.read(16) != b'TORFC-HS-SWITCH\0':
            sys.exit('hs.py: marker not found at the logged address')
        if sys.argv[1] != 'show':
            mem.seek(addr)
            mem.write(struct.pack('<I', 1 if sys.argv[1] == 'on' else 0))
        mem.seek(addr)
        print('hidden sides', 'on' if struct.unpack('<I', mem.read(4))[0] else 'off')


if __name__ == '__main__':
    main()
