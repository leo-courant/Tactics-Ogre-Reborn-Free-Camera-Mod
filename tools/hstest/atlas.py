#!/usr/bin/env python3
"""Decode a battle map's colour atlas, for tools/hstest/render (ticket 16).

  atlas.py MAP.dat OUT.rgba [OUT.png]

The atlas is the first btx in the map's texture section (C): format 13 is BC7,
2048x1024, the blocks starting 0x60 after "btx". OUT.rgba is raw RGBA, row by row.
Needs Pillow (its "bcn" decoder reads BC7); a venv outside the repo is enough.
Decoded game data stays out of git: write under analysis/.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'mapfile'))
from bgmap import BgMap  # noqa: E402
from PIL import Image  # noqa: E402


def main():
    m = BgMap(sys.argv[1])
    b, c = m.b, m.sections['C']
    i = b.find(b'btx', c, c + 0x10000)
    if i < 0:
        sys.exit('no btx in the texture section')
    w, h = struct.unpack_from('<HH', b, i + 8)
    fmt = b[i + 0x10]
    if fmt != 13:
        sys.exit(f'atlas format {fmt}, only 13 (BC7) is known')
    img = Image.frombytes('RGBA', (w, h), b[i + 0x60:i + 0x60 + w * h], 'bcn', 7)
    with open(sys.argv[2], 'wb') as f:
        f.write(img.tobytes())
    if len(sys.argv) > 3:
        img.convert('RGB').save(sys.argv[3])
    print(sys.argv[2], w, 'x', h)


if __name__ == '__main__':
    main()
