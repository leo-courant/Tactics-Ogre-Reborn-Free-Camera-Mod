#!/usr/bin/env python3
"""notice.py: read or set the Version Notice's analysis switch in the running game (ticket 83).

Analysis tool only, for checks in one session; players have no such switch.
Runs on the HOST (it opens /proc/PID/mem): from the VS Code Flatpak,
    flatpak-spawn --host python3 tools/memscan/notice.py [NAME=VALUE ...] [fps]

With no argument it prints the fields; `fps` counts the frames the game
records over 5 seconds. The fields (mod/src/notice.c):
  on     0 draws nothing, 1 as the mod ships
  where  0 last in the frame's command list (as shipped), 1 before the layers
  space  through positions: 0 the game's 480 x 270 screen (as shipped),
         1 -1..1 with y up, 2 the render target's pixels
  force  1 shows the line whatever the screen (after the title screen too)
  frames written by the mod: frames recorded so far

The switch's address is in the mod's log (tor-free-camera.log in the game
folder), on the "notice: frame record ... hooked" line.
"""
import os
import re
import struct
import sys
import time

GAME = os.path.expanduser('~/.local/share/Steam/steamapps/common/Tactics Ogre Reborn')
EXE = 'Tactics Ogre Reborn.exe'
MARKER = b'TORFC-NOTICE-SW\0'
FIELDS = ['on', 'where', 'space', 'force', 'frames']


def find_game():
    for p in os.listdir('/proc'):
        if p.isdigit():
            try:
                with open(f'/proc/{p}/maps') as f:
                    if EXE in f.read():
                        return int(p)
            except OSError:
                pass
    sys.exit('notice.py: game not running')


def main():
    sets = {}
    fps = False
    for arg in sys.argv[1:]:
        if arg == 'fps':
            fps = True
            continue
        name, _, value = arg.partition('=')
        if name not in FIELDS or not value.isdigit():
            sys.exit(__doc__)
        sets[name] = int(value)
    log = open(os.path.join(GAME, 'tor-free-camera.log'), encoding='utf-8', errors='replace').read()
    m = re.search(r'notice: frame record .* switch at ([0-9A-Fa-fx]+)', log)
    if not m:
        sys.exit('notice.py: no notice switch in the mod log (is this build of the mod installed?)')
    addr = int(m.group(1), 16)
    with open(f'/proc/{find_game()}/mem', 'r+b', buffering=0) as mem:
        mem.seek(addr - 16)
        if mem.read(16) != MARKER:
            sys.exit('notice.py: marker not found at the logged address')
        for name, value in sets.items():
            mem.seek(addr + 4 * FIELDS.index(name))
            mem.write(struct.pack('<I', value))
        mem.seek(addr)
        values = struct.unpack('<5I', mem.read(20))
        print('notice', ' '.join(f'{n}={v}' for n, v in zip(FIELDS, values)))
        if fps:
            t0, f0 = time.monotonic(), values[4]
            time.sleep(5)
            mem.seek(addr + 16)
            f1, t1 = struct.unpack('<I', mem.read(4))[0], time.monotonic()
            print(f'{(f1 - f0) / (t1 - t0):.2f} fps over {t1 - t0:.1f} s')


if __name__ == '__main__':
    main()
