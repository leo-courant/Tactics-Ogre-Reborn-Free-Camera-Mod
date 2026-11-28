#!/usr/bin/env python3
"""hs.py: switch the mod's Hidden Sides off and on in the running game (tickets 13, 14, 16).

Analysis tool only, for before/after captures in one session; players have no
such switch. Runs on the HOST (it opens /proc/PID/mem): from the VS Code Flatpak,
    flatpak-spawn --host python3 tools/memscan/hs.py on|off|t16|t13|farlight|noedits|show

  on        as the mod ships them
  t16       ticket 16's castle backs: the whole front mirrored, gate and all
  t13       ticket 13's textures (each piece copies its far side) and light
  farlight  ticket 16's textures, lit as their far side is (ticket 13's light)
  noedits   today's generator without the user's painted tiles (ticket 19); switching
            back to on reads the edits folder again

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
    modes = {'off': 0, 'on': 1, 't16': 1 | 8, 't13': 1 | 2 | 4, 'farlight': 1 | 4, 'noedits': 1 | 16}
    if len(sys.argv) != 2 or sys.argv[1] not in list(modes) + ['show']:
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
            mem.write(struct.pack('<I', modes[sys.argv[1]]))
        mem.seek(addr)
        v = struct.unpack('<I', mem.read(4))[0]
        print('hidden sides', next((k for k, m in modes.items() if m == v), v))


if __name__ == '__main__':
    main()
