#!/usr/bin/env python3
"""peek.py: read (and for `lift`, write) the running game's memory for map work (ticket 12).

Analysis tool only; nothing here ships in the mod. Runs on the HOST (it opens
/proc/PID/mem): from the VS Code Flatpak, call it as
    flatpak-spawn --host python3 tools/memscan/peek.py CMD ...

    strs ADDR...            printable strings around each address
    hex ADDR LEN            hex dump (both hex)
    vt GLOBAL IDX...        the object a global points to, and these slots of its vtable
                            (e.g. vt 140f6c500 12 13: the D3D11 context's DrawIndexed, Draw)
    alpha ADDR COUNT        histogram of the colour alpha byte in a 36-byte vertex block
    lift ADDR FIRST LAST DY add DY to y of vertices FIRST..LAST of a vertex block (writes!)

Map vertex blocks are described in docs/battle-maps.md; find one with
`memscan find PID <hex of the map name>` and the offsets there.
"""
import collections
import os
import re
import struct
import sys


def find_game():
    for p in os.listdir('/proc'):
        if p.isdigit():
            try:
                with open(f'/proc/{p}/maps') as f:
                    if 'Tactics Ogre Reborn.exe' in f.read():
                        return int(p)
            except OSError:
                pass
    sys.exit('game not running')


PID = find_game()
MEM = open(f'/proc/{PID}/mem', 'rb')


def rd(a, n):
    MEM.seek(a)
    return MEM.read(n)


def q(a):
    return struct.unpack('<Q', rd(a, 8))[0]


def main():
    cmd, args = sys.argv[1], sys.argv[2:]
    if cmd == 'strs':
        for a in args:
            a = int(a, 16)
            print(hex(a), [m.group().decode() for m in re.finditer(rb'[ -~]{4,}', rd(a - 32, 96))])
    elif cmd == 'hex':
        a, n = int(args[0], 16), int(args[1], 16)
        b = rd(a, n)
        for i in range(0, n, 16):
            print(f'{a + i:012x} ' + b[i:i + 16].hex(' '))
    elif cmd == 'vt':
        o = q(int(args[0], 16))
        vt = q(o)
        print('object', hex(o), 'vtable', hex(vt))
        for i in args[1:]:
            print(i, hex(q(vt + 8 * int(i))))
    elif cmd == 'alpha':
        a, n = int(args[0], 16), int(args[1])
        b = rd(a, n * 36)
        print(sorted(collections.Counter(b[36 * i + 27] for i in range(n)).items()))
    elif cmd == 'lift':
        a, i0, i1, dy = int(args[0], 16), int(args[1]), int(args[2]), float(args[3])
        with open(f'/proc/{PID}/mem', 'r+b') as w:
            for i in range(i0, i1 + 1):
                o = a + 36 * i + 4
                y = struct.unpack('<f', rd(o, 4))[0]
                w.seek(o)
                w.write(struct.pack('<f', y + dy))
        print('lifted', i1 - i0 + 1, 'vertices by', dy)
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
