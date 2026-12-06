#!/usr/bin/env python3
"""Read a battle map file (Data/bg/bgNNN_NN_cN_tNN.dat) and report on its Hidden Sides (ticket 12).

Analysis tool only: it reads the game's files from the install folder and writes nothing
into the repo. The format notes are in docs/battle-maps.md.

  bgmap.py info FILE.dat          header, sizes, the map's grid and its faces by direction
  bgmap.py census DIR|FILE...     one line per map: faces by direction, and how much
                                  riser area each side direction needs and has
  bgmap.py heights FILE.dat       the height grid, one row per z
  bgmap.py dump FILE.dat OUT      the raw vertex block (count x 36 bytes) to OUT, for
                                  tools/hstest (ticket 13); OUT must be outside the repo
                                  or under analysis/ (decrypted game data stays out of git)

A map file is encrypted (decrypt.py), then a zip holding one file, "pack":
  pack   "pakd", count, offsets[count+1], ids[count]; entry 0 is the map, the others
         are texture sets (btx) for the map's numbered objects (Mapobj<id>).
  map    +0x00 u32 0, u32 size, u16 1, u16 0x10, u32 0
         +0x10 name[16]; offsets below are relative to +0x10
         +0x20 u32 0, u32 size, then section offsets A..J
         +0x50 u16 cells, u16 ?, u16 32, u16 width (x), u16 depth (z), u16 max height
  A      one record per cell (x fastest): u32 size, ..., +0x70 the triangles drawn over
         this cell, 12 bytes each: u16 v0, v1, v2 (vertex numbers), u16 owner x, owner z, 0
  D      the mesh: a block header, then (at the block whose header reads count, 36, 32)
         count vertices of 36 bytes: position xyz, normal xyz (f32), colour (BGRA u32),
         uv (f32); a non-indexed triangle list, triangle k = vertices 3k..3k+2.
         Units: x and z in cells, y in steps of 1/sqrt(6). A second stream follows
         (count, 8 bytes per vertex: two colours). The 39 story-room files then carry
         one or two painted pictures as btx, named bgNNN_XX_p00-<hash> (ticket 33).
  C     textures (names like bg000_00_c1_t00-<hash>)
"""
import io
import math
import os
import re
import struct
import sys
import zipfile
from collections import Counter, defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from decrypt import decrypt  # noqa: E402

STEP = 1 / math.sqrt(6)
DIRS = {'+x': (1, 0), '-x': (-1, 0), '+z': (0, 1), '-z': (0, -1)}


class BgMap:
    def __init__(self, path):
        self.path = path
        self.name = os.path.basename(path)
        raw = decrypt(open(path, 'rb').read())
        pack = zipfile.ZipFile(io.BytesIO(raw)).read('pack')
        if pack[:4] != b'pakd':
            raise ValueError('not a pakd pack')
        n = struct.unpack_from('<I', pack, 4)[0]
        offs = struct.unpack_from('<%dI' % (n + 1), pack, 8)
        self.ids = struct.unpack_from('<%dI' % n, pack, 8 + 4 * (n + 1))
        m = pack[offs[0]:offs[1]]
        self.mapname = m[0x10:0x20].split(b'\0')[0].decode()
        self.b = m[0x10:]
        hdr = struct.unpack_from('<12I', self.b, 0x10)
        self.size = hdr[1]
        self.sections = dict(zip('ABCDEFGHIJ', hdr[2:12]))
        (self.cells, self.u1, self.u2, self.width, self.depth,
         self.maxh) = struct.unpack_from('<6H', self.b, 0x40)
        self.verts = self._vertices()
        self.tris = [self.verts[3 * k:3 * k + 3] for k in range(len(self.verts) // 3)]
        self.pictures = self._pictures()

    def _pictures(self):
        """Names of the painted pictures in section D, after the mesh (bgNNN_XX_p00-<hash>, ticket 33):
        only the story rooms have one, and the game draws it instead of the atlas."""
        d, b = self.sections['D'], self.b
        end = min([o for o in self.sections.values() if o > d] or [len(b)])
        out, i = [], b.find(b'btx\0', d, end)
        while i >= 0:
            name = b[i + 0x34:i + 0x80].split(b'\0')[0].decode(errors='replace')
            if re.search(r'_p\d\d-', name):
                out.append(name)
            i = b.find(b'btx\0', i + 4, end)
        return out

    def _vertices(self):
        d = self.sections['D']
        b = self.b
        for o in range(d, d + 0x400, 4):
            size, count, stride, start = struct.unpack_from('<4I', b, o)
            if stride == 36 and start == 32 and count and count % 3 == 0 and size >= count * 36:
                v = o + start
                self.raw_vertices = b[v:v + 36 * count]
                return [struct.unpack_from('<3f3fI2f', b, v + 36 * i) for i in range(count)]
        raise ValueError('vertex block not found')

    @staticmethod
    def direction(t):
        nx, ny, nz = t[0][3:6]
        if ny > 0.9:
            return 'up'
        if ny < -0.9:
            return 'down'
        for name, (dx, dz) in DIRS.items():
            if nx * dx + nz * dz > 0.9:
                return name
        return 'other'

    def faces(self):
        return Counter(self.direction(t) for t in self.tris)

    def heights(self):
        """Top of each cell in steps (from the up-facing triangles over it), None if none."""
        tops = defaultdict(list)
        for t in self.tris:
            if self.direction(t) != 'up':
                continue
            cx = min(int(sum(v[0] for v in t) / 3), self.width - 1)
            cz = min(int(sum(v[2] for v in t) / 3), self.depth - 1)
            tops[(cx, cz)] += [v[1] for v in t]
        h = {}
        flat = True
        for k, ys in tops.items():
            h[k] = max(ys) / STEP
            if max(ys) - min(ys) > 1e-3:
                flat = False
        return h, flat

    def risers(self):
        """Riser cells (cell edge x one step) each side direction needs, and how many
        an existing face of that direction covers. Off the map counts as height 0.
        Cells whose top is sloped have no up-facing triangle and count as height 0, so
        on maps with slopes the numbers are approximate."""
        h, _ = self.heights()

        def hh(x, z):
            return h.get((x, z), 0.0) if 0 <= x < self.width and 0 <= z < self.depth else 0.0
        cover = defaultdict(set)
        for t in self.tris:
            d = self.direction(t)
            if d not in DIRS:
                continue
            a, s = (0, 2) if d in ('+x', '-x') else (2, 0)
            plane = round(t[0][a] * 8) / 8
            ss = [v[s] for v in t]
            ys = [v[1] / STEP for v in t]
            for i in range(1, 8):
                for j in range(1, 8 - i):
                    w0, w1 = i / 8, j / 8
                    w2 = 1 - w0 - w1
                    cover[d].add((plane, int(w0 * ss[0] + w1 * ss[1] + w2 * ss[2]),
                                  int(w0 * ys[0] + w1 * ys[1] + w2 * ys[2])))
        need = Counter()
        have = Counter()
        for x in range(self.width):
            for z in range(self.depth):
                hc = hh(x, z)
                for d, (dx, dz) in DIRS.items():
                    hn = hh(x + dx, z + dz)
                    if hc - hn < 0.5:
                        continue
                    if d == '+x':
                        plane, s = x + 1, z
                    elif d == '-x':
                        plane, s = x, z
                    elif d == '+z':
                        plane, s = z + 1, x
                    else:
                        plane, s = z, x
                    for y in range(int(round(hn)), int(round(hc))):
                        need[d] += 1
                        if (float(plane), s, y) in cover[d]:
                            have[d] += 1
        return need, have


def census(paths):
    files = []
    for p in paths:
        if os.path.isdir(p):
            files += sorted(os.path.join(p, f) for f in os.listdir(p) if f.endswith('.dat'))
        else:
            files.append(p)
    print('file grid faces(up +x +z -x -z other) flat risers-needed(+x +z -x -z) risers-present(-x -z)')
    for f in files:
        try:
            m = BgMap(f)
        except Exception as e:  # noqa: BLE001
            print(os.path.basename(f), 'ERROR', e)
            continue
        fc = m.faces()
        _, flat = m.heights()
        need, have = m.risers()
        print(m.name, f'{m.width}x{m.depth}',
              fc['up'], fc['+x'], fc['+z'], fc['-x'], fc['-z'], fc['other'] + fc['down'],
              'flat' if flat else 'SLOPES',
              need['+x'], need['+z'], need['-x'], need['-z'], have['-x'], have['-z'],
              flush=True)


def main():
    cmd = sys.argv[1]
    if cmd == 'census':
        census(sys.argv[2:])
        return
    m = BgMap(sys.argv[2])
    if cmd == 'info':
        print(m.name, m.mapname, 'ids', m.ids)
        print('grid', m.width, 'x', m.depth, 'cells', m.cells, 'max height', m.maxh,
              'unknown', m.u1, m.u2)
        print('sections', {k: hex(v) for k, v in m.sections.items()})
        print('vertices', len(m.verts), 'triangles', len(m.tris), 'faces', dict(m.faces()))
        need, have = m.risers()
        print('risers needed', dict(need), 'present', dict(have))
    elif cmd == 'dump':
        with open(sys.argv[3], 'wb') as f:
            f.write(m.raw_vertices)
        print(sys.argv[3], len(m.verts), 'vertices')
    elif cmd == 'heights':
        h, flat = m.heights()
        print('flat tops' if flat else 'some tops are not flat')
        for z in range(m.depth):
            print(' '.join('%2d' % round(h.get((x, z), -1)) for x in range(m.width)))


if __name__ == '__main__':
    main()
