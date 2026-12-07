#!/usr/bin/env python3
"""mapview: see a battle map cell by cell, at any yaw, for one or more generator builds (ticket 62).

  tools/mapview/mapview.sh MAP [MAP...] [--angles 45,90,...,315] [--var NAME=GENDIR[:EDITS]]...
                           [--row z=N|x=N]... [--out DIR] [--work DIR] [--say TEXT] [--bg DIR]

MAP is a map file (Data/bg/bgNNN_NN_cN_tNN.dat) or its name (bg111_05_c0_t00), found in the game's Data/bg.
A variant is a generator build: GENDIR holds hidden_sides.c and hidden_sides.h (and its own hstest.c, else
tools/hstest/hstest.c is used); EDITS is auto (the user's painted tiles and base cuts, read from mod/edits,
never written), none, or an edits file. Default: one variant, today=mod/src:auto. The sources are copied
into the work folder and built there, so GENDIR is only read.

For each map, the game's own 0 degrees once (the reference), then for each turned angle and each variant:
  labels   the render, the cell grid drawn on the tops and each visible top labelled x,z
  rowcut   a side elevation of a row of cells, seen from the side that angle shows: each cell's top and
           foot, the game's own sides at 0 degrees against each variant's turned shape
  depth    top-down, turned as the render is, each cell coloured by how far its column hangs under its top
  sky      the render with sky in two colours: blue past or under the island, red through a cell's solid
           (from its top to its foot); faces with nothing closed behind them tinted red
and OUT/index.html, the pictures side by side (plain page, relative paths). OUT/MAP/cells-VARIANT.txt holds
the numbers behind the pictures, OUT/MAP/labels-VARIANT-ANGLE.json where each label sits in the render.

Rows: --row z=N or x=N (repeatable); default, for each axis, the row with the most cells (the one nearest
the middle when tied). Nothing is set per map: a cell's top and foot are read off the meshes (the game's,
the generator's), and whether a map floats is the generator's own answer.

Needs Pillow (run it through mapview.sh, which uses the editor's venv) and Zig (as the editor does).
Offline only: it writes nothing but the work folder and OUT. See README.md beside it."""
import argparse
import hashlib
import html
import json
import math
import os
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'mapfile'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'editor'))
from bgmap import BgMap  # noqa: E402
import meshes  # noqa: E402
from PIL import Image, ImageChops, ImageDraw, ImageFont  # noqa: E402

STEP = 0.40824829
W, H = 1920, 1080
SKY = (255, 225, 0)
MAXW = 1600
F0, U0 = (-0.612, -0.5, -0.612), (-0.354, 0.866, -0.354)  # the checker's camera at 0 degrees


def font(name, size):
    try:
        return ImageFont.truetype(f'/usr/share/fonts/dejavu/{name}.ttf', size)
    except OSError:
        return ImageFont.load_default()


FT = font('DejaVuSans-Bold', 18)
FN = font('DejaVuSans', 15)
FS = font('DejaVuSansCondensed', 11)
FSB = font('DejaVuSansCondensed-Bold', 12)
FL = font('DejaVuSansCondensed-Bold', 12)


# ---------------------------------------------------------------- inputs and builds

def zig():
    if os.environ.get('ZIG'):
        return os.environ['ZIG']
    pinned = os.path.expanduser('~/.local/opt/zig-x86_64-linux-0.17.1/zig')
    return pinned if os.access(pinned, os.X_OK) else shutil.which('zig') or pinned


def default_bg():
    from serve import default_bg as d  # the editor's search of the Steam libraries
    return d()


def sha(paths, extra=''):
    h = hashlib.sha1(extra.encode())
    for p in paths:
        h.update(open(p, 'rb').read())
    return h.hexdigest()[:12]


def build_generator(gendir, work):
    """Copies GENDIR's hidden_sides.c/.h (and hstest.c, else tools/hstest's) into the work folder and builds
    hstest there, once per set of sources. Returns its path."""
    c, h = os.path.join(gendir, 'hidden_sides.c'), os.path.join(gendir, 'hidden_sides.h')
    t = os.path.join(gendir, 'hstest.c')
    t = t if os.path.exists(t) else os.path.join(ROOT, 'tools', 'hstest', 'hstest.c')
    for p in (c, h):
        if not os.path.exists(p):
            sys.exit(f'{gendir}: no {os.path.basename(p)} (a generator folder holds hidden_sides.c and .h)')
    d = os.path.join(work, 'build', 'hs-' + sha([c, h, t]))
    exe = os.path.join(d, 'hstest')
    if os.path.exists(exe):
        return exe
    os.makedirs(d, exist_ok=True)
    shutil.copy(c, d), shutil.copy(h, d)
    src = open(t, encoding='utf-8').read()
    src = src.replace('#include "../../mod/src/hidden_sides.h"', '#include "hidden_sides.h"')
    open(os.path.join(d, 'hstest.c'), 'w', encoding='utf-8').write(src)
    print('building the generator of', gendir, 'in', d, flush=True)
    # baseline x86-64, as the DLL is built (this CPU's FMA rounds a few clips differently)
    subprocess.run([zig(), 'cc', '-O2', '-mcpu=baseline', '-std=gnu11', '-Wall', '-Wextra', '-I', d, '-o', exe,
                    os.path.join(d, 'hstest.c'), os.path.join(d, 'hidden_sides.c'), '-lm'], check=True,
                   env=dict(os.environ, ZIG_GLOBAL_CACHE_DIR=os.path.join(work, 'build', 'zigcache'),
                            ZIG_LOCAL_CACHE_DIR=os.path.join(work, 'build', 'zigcache')))
    return exe


def build_checker(work):
    src = os.path.join(HERE, 'check.c')
    d = os.path.join(work, 'build', 'check-' + sha([src]))
    exe = os.path.join(d, 'check')
    if not os.path.exists(exe):
        os.makedirs(d, exist_ok=True)
        print('building the renderer (tools/mapview/check.c) in', d, flush=True)
        subprocess.run([zig(), 'cc', '-O2', '-mcpu=baseline', '-std=gnu11', '-o', exe, src, '-lm'], check=True,
                       env=dict(os.environ, ZIG_GLOBAL_CACHE_DIR=os.path.join(work, 'build', 'zigcache'),
                                ZIG_LOCAL_CACHE_DIR=os.path.join(work, 'build', 'zigcache')))
    return exe


def decode_map(dat, work):
    """The map's vertex block, colour atlas (raw RGBA 2048x1024) and cut-out mask, decoded once."""
    name = os.path.basename(dat)[:-4]
    d = os.path.join(work, 'maps')
    os.makedirs(d, exist_ok=True)
    p = {k: os.path.join(d, f'{name}.{k}') for k in ('bin', 'rgba', 'mask')}
    if not all(os.path.exists(x) for x in p.values()):
        m = BgMap(dat)
        open(p['bin'], 'wb').write(m.raw_vertices)
        open(p['mask'], 'wb').write(meshes.cutout_mask(m))
        r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'hstest', 'atlas.py'), dat, p['rgba']],
                           capture_output=True, text=True)
        if r.returncode:
            print(f'{name}: no atlas ({r.stderr.strip() or r.stdout.strip()}); drawing it grey', flush=True)
            open(p['rgba'], 'wb').write(bytes((150, 150, 150, 255)) * (2048 * 1024))
    return p


def user_edits(name, raw, bg, work):
    """The user's edits for this map as the game reads them (meshes.py's merge of the map's files in mod/edits,
    same-maps.txt's meshes counted as one map), copied into the work folder. None if the map has none."""
    key = meshes.key_of(raw)
    fam = [key]
    cache_p = os.path.join(work, 'maps', 'keys.json')
    try:
        keys = json.load(open(cache_p))
    except (OSError, ValueError):
        keys = {}
    for names in meshes.same_maps():
        if not any(n[:6] == name[:6] for n in names):
            continue
        ks = []
        for n in names:
            if n not in keys and os.path.exists(os.path.join(bg, n + '.dat')):
                keys[n] = meshes.key_of(BgMap(os.path.join(bg, n + '.dat')).raw_vertices)
            if n in keys:
                ks.append(keys[n])
        if key in ks:
            fam = list(dict.fromkeys(ks))
            break
    json.dump(keys, open(cache_p, 'w'))
    files = meshes.edit_files()
    by_key = meshes.files_by_key(files)
    fs = [f for k in fam for f in sorted(by_key.get(k, []))]
    if not fs:
        return None
    text = meshes.merged([open(os.path.join(meshes.EDITS, f), encoding='utf-8').read() for f in fs], {k: fam for k in fam})
    out = os.path.join(work, 'edits', name + '.txt')
    os.makedirs(os.path.dirname(out), exist_ok=True)
    open(out, 'w', encoding='utf-8').write(text)
    return out


# ---------------------------------------------------------------- the meshes, cell by cell

def faces_of(raw, src, ws=None, skip=None):
    """[(three points, outward unit normal, src)], the normal from the winding (ws: the sign that makes the
    game's own faces agree with their stored normals; found from the game's mesh when not given)."""
    vs = list(struct.iter_unpack('<3f3fI2f', raw))
    out, wind = [], 0
    for t in range(len(vs) // 3):
        a, b, c = (vs[3 * t + k] for k in range(3))
        u = [b[i] - a[i] for i in range(3)]
        w = [c[i] - a[i] for i in range(3)]
        g = (u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0])
        wind += 1 if g[0] * a[3] + g[1] * a[4] + g[2] * a[5] > 0 else -1
        out.append(([a[:3], b[:3], c[:3]], g))
    if ws is None:
        ws = 1 if wind >= 0 else -1
    res = []
    for t, (p, g) in enumerate(out):
        if skip and t in skip:
            continue
        ln = math.sqrt(g[0] ** 2 + g[1] ** 2 + g[2] ** 2)
        if ln == 0:
            continue
        res.append((p, tuple(ws * x / ln for x in g), src))
    return res, ws


def at_centres(p):
    """[(cell, y)]: the cell centres inside the triangle's top-down shadow, with its height there."""
    xs, zs = [q[0] for q in p], [q[2] for q in p]
    (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = p
    d = (z1 - z2) * (x0 - x2) + (x2 - x1) * (z0 - z2)
    if abs(d) < 1e-9:
        return []
    out = []
    for cx in range(math.ceil(min(xs) - 0.5), math.floor(max(xs) - 0.5) + 1):
        for cz in range(math.ceil(min(zs) - 0.5), math.floor(max(zs) - 0.5) + 1):
            px, pz = cx + 0.5, cz + 0.5
            a = ((z1 - z2) * (px - x2) + (x2 - x1) * (pz - z2)) / d
            b = ((z2 - z0) * (px - x2) + (x0 - x2) * (pz - z2)) / d
            c = 1 - a - b
            if a >= -1e-5 and b >= -1e-5 and c >= -1e-5:
                out.append(((cx, cz), a * y0 + b * y1 + c * y2))
    return out


def clip(poly, lo, hi):
    """The polygon [(h, y)] cut to lo <= h <= hi."""
    for edge, sgn in ((lo, 1), (hi, -1)):
        out = []
        for i in range(len(poly)):
            a, b = poly[i - 1], poly[i]
            ina, inb = sgn * (a[0] - edge) >= 0, sgn * (b[0] - edge) >= 0
            if ina != inb:
                t = (edge - a[0]) / (b[0] - a[0])
                out.append((edge, a[1] + t * (b[1] - a[1])))
            if inb:
                out.append(b)
        poly = out
        if not poly:
            break
    return poly


def side_cells(p, n):
    """[(cell, lowest y, highest y)]: a side face cut into the cells it stands against (the cell just behind
    it, one cell-wide strip at a time)."""
    ax, al = (0, 2) if abs(n[0]) >= abs(n[2]) else (2, 0)
    perp = sum(q[ax] for q in p) / 3 - 0.05 * (1 if n[ax] > 0 else -1)
    pc = math.floor(perp)
    hs = [q[al] for q in p]
    poly = [(q[al], q[1]) for q in p]
    out = []
    for k in range(math.floor(min(hs)), math.ceil(max(hs))):
        c = clip(poly, k, k + 1)
        if len(c) < 3 or max(q[0] for q in c) - min(q[0] for q in c) < 0.02:
            continue
        cell = (pc, k) if ax == 0 else (k, pc)
        out.append((cell, min(q[1] for q in c), max(q[1] for q in c)))
    return out


def tops_of(stock):
    tops = {}
    for p, n, _ in stock:
        if n[1] > 0.3:
            for c, y in at_centres(p):
                tops[c] = max(tops.get(c, -1e9), y)
    return tops


def analyse(faces, tops):
    """{cell: {top, under, side, own, new, foot, hang}} in steps. under: the highest face looking down below the
    top at the cell's centre; side: the lowest point of the cell's side faces (own: the game's, new: the
    generator's); foot: the lower of under and side; hang: top - foot. On a floating map run_map then sets each
    base cell's foot to where the generator ends its block (base: the generator's base table, -B), as a
    block's inner cells have no side or underside drawn to read it from."""
    cs = {c: dict(top=t, under=None, side=None, own=None, new=None, base=None) for c, t in tops.items()}
    for p, n, src in faces:
        if n[1] < -0.3:
            for c, y in at_centres(p):
                e = cs.get(c)
                if e and y < e['top'] - 0.05 and (e['under'] is None or y > e['under']):
                    e['under'] = y
        elif abs(n[1]) <= 0.3:
            for c, lo, hi in side_cells(p, n):
                e = cs.get(c)
                if not e or lo > e['top'] - 0.05:
                    continue
                for k in ('side', 'new' if src else 'own'):
                    if e[k] is None or lo < e[k]:
                        e[k] = lo
    for e in cs.values():
        for k in ('top', 'under', 'side', 'own', 'new'):
            if e[k] is not None:
                e[k] /= STEP
        ft = [v for v in (e['under'], e['side']) if v is not None and v < e['top'] - 0.1]
        e['foot'] = min(ft) if ft else None
        e['hang'] = e['top'] - e['foot'] if ft else None
    return cs


def solid_file(cs, floating, bottom, path):
    """The checker's SOLID: x z top foot (steps), the solid each cell should be. A floating map's cell stands
    from its top to its foot (cells without one are left out); a ground map's goes down to the map's bottom
    unless a face looks down under it (an arch, a bridge)."""
    with open(path, 'w') as o:
        for (x, z), e in sorted(cs.items()):
            if floating:
                if e['foot'] is None:
                    continue
                foot = e['foot']
            else:
                foot = e['under'] if e['under'] is not None else bottom
            o.write(f"{x} {z} {e['top']:.3f} {foot:.3f}\n")


# ---------------------------------------------------------------- camera

def camera(yaw):
    a = math.radians(yaw)
    c, s = math.cos(a), math.sin(a)
    rot = lambda v: (v[0] * c + v[2] * s, v[1], -v[0] * s + v[2] * c)  # noqa: E731 (the checker's rot_y)
    f, u = rot(F0), rot(U0)
    fl = math.sqrt(sum(x * x for x in f))
    f = tuple(x / fl for x in f)
    r = (f[1] * u[2] - f[2] * u[1], f[2] * u[0] - f[0] * u[2], f[0] * u[1] - f[1] * u[0])
    rl = math.sqrt(sum(x * x for x in r))
    return f, tuple(x / rl for x in r)


def compass(v):
    """The side a horizontal direction points to, as +x, -z, ..."""
    return ('+x' if v[0] > 0 else '-x') if abs(v[0]) > abs(v[2]) else ('+z' if v[2] > 0 else '-z')


# ---------------------------------------------------------------- pictures

def bbox(paths, pad=24):
    box = None
    for p in paths:
        im = Image.open(p).convert('RGB')
        b = ImageChops.difference(im, Image.new('RGB', im.size, SKY)).getbbox()
        if b:
            box = b if box is None else (min(box[0], b[0]), min(box[1], b[1]), max(box[2], b[2]), max(box[3], b[3]))
    box = box or (0, 0, W, H)
    return (max(0, box[0] - pad), max(0, box[1] - pad), min(W, box[2] + pad), min(H, box[3] + pad))


def tag(im, text):
    d = ImageDraw.Draw(im)
    w = d.textlength(text, font=FN)
    d.rectangle((0, 0, w + 12, 24), fill='white')
    d.text((6, 3), text, fill='black', font=FN)


def save(im, path):
    if im.width > MAXW:
        im = im.resize((MAXW, round(im.height * MAXW / im.width)), Image.LANCZOS)
    im.convert('RGB').save(path, quality=88)


def label_point(ps):
    """Where a cell's label goes: among the pixels of its visible top, the one nearest their centre that is at
    least 8 pixels inside (or as far inside as any is), so it lands on the cell's own top even when another
    face hides part of it (the plain centre of an L-shaped top can fall on the face in front)."""
    xs, ys = [p[0] for p in ps], [p[1] for p in ps]
    bx, by = min(xs), min(ys)
    bw, bh = max(xs) - bx + 1, max(ys) - by + 1
    d = [0] * (bw * bh)
    for x, y in ps:
        d[(y - by) * bw + x - bx] = 1 << 20
    for j in range(bh):  # city-block distance to the nearest pixel not of this top, two passes
        for i in range(bw):
            k = j * bw + i
            if d[k]:
                d[k] = min(d[k], d[k - 1] + 1 if i else 1, d[k - bw] + 1 if j else 1)
    for j in range(bh - 1, -1, -1):
        for i in range(bw - 1, -1, -1):
            k = j * bw + i
            if d[k]:
                d[k] = min(d[k], d[k + 1] + 1 if i < bw - 1 else 1, d[k + bw] + 1 if j < bh - 1 else 1)
    mx, my = sum(xs) / len(ps), sum(ys) / len(ps)
    return max(ps, key=lambda p: (min(d[(p[1] - by) * bw + p[0] - bx], 8), -((p[0] - mx) ** 2 + (p[1] - my) ** 2)))


def labels_picture(clean, cells, box, out, title, json_out):
    """The render with the cell grid drawn on the tops and each visible top's cell x,z at the middle of what
    shows of it (label_point; cells with under 60 visible top pixels go unlabelled). Cells are read off the render itself
    (the checker's CELLS file: per pixel the cell of the point seen, and whether it is a top)."""
    im = Image.open(clean).convert('RGB')
    b = open(cells, 'rb').read()
    x0, y0, x1, y1 = box
    px = im.load()

    def cell(x, y):
        i = 5 * (y * W + x)
        if b[i + 4] == 0:
            return None
        cx, cz = struct.unpack_from('<hh', b, i)
        return None if cx == -32768 else (cx, cz)
    pts = {}
    prev = [cell(x, y0) for x in range(x0, x1)]
    for y in range(y0, y1):
        cur = prev
        nxt = [cell(x, y + 1) for x in range(x0, x1)] if y + 1 < H else [None] * (x1 - x0)
        for j, c in enumerate(cur):
            if c is None:
                continue
            pts.setdefault(c, []).append((x0 + j, y))
            r = cur[j + 1] if j + 1 < len(cur) else None
            if r != c or nxt[j] != c:
                px[x0 + j, y] = (20, 20, 20)
        prev = nxt
    d = ImageDraw.Draw(im)
    pos = {}
    for (cx, cz), ps in pts.items():
        if len(ps) < 60:
            continue
        x, y = label_point(ps)
        t = f'{cx},{cz}'
        pos[t] = [x, y, len(ps)]
        w = d.textlength(t, font=FL)
        d.text((x - w / 2, y - 7), t, font=FL, fill='black', stroke_width=2, stroke_fill='white')
    json.dump(pos, open(json_out, 'w'))
    im = im.crop(box)
    tag(im, title)
    save(im, out)


def sky_picture(sky, box, out, title):
    im = Image.open(sky).convert('RGB').crop(box)
    tag(im, title)
    save(im, out)


def ramp(t):
    a, b = (250, 240, 200), (90, 40, 10)
    t = max(0.0, min(1.0, t))
    return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))


def depth_picture(cs, yaw, out, title):
    """Top-down, turned as the render at this angle is (the far side up), each cell coloured by its hang."""
    f, r = camera(yaw)
    fh = (f[0], 0, f[2])
    fl = math.hypot(f[0], f[2])
    fh = (fh[0] / fl, 0, fh[2] / fl)

    def sc(x, z):
        return x * r[0] + z * r[2], -(x * fh[0] + z * fh[2])
    pts = [sc(x + i, z + k) for (x, z) in cs for i in (0, 1) for k in (0, 1)]
    u0, u1 = min(p[0] for p in pts), max(p[0] for p in pts)
    v0, v1 = min(p[1] for p in pts), max(p[1] for p in pts)
    s = min(62.0, (MAXW - 40) / (u1 - u0))
    Wd = max(round((u1 - u0) * s) + 40, 900)
    Hd = round((v1 - v0) * s) + 40 + 40 + 80
    S = Image.new('RGB', (Wd, Hd), 'white')
    d = ImageDraw.Draw(S)
    d.text((6, 8), title, fill='black', font=FT)
    ox = (Wd - (u1 - u0) * s) / 2 - u0 * s
    oy = 50 - v0 * s
    MAXH = 30
    for (x, z), e in cs.items():
        poly = [sc(x, z), sc(x + 1, z), sc(x + 1, z + 1), sc(x, z + 1)]
        poly = [(ox + a * s, oy + b * s) for a, b in poly]
        h = e['hang']
        col = (255, 255, 255) if h is None else ramp(h / MAXH)
        und = e['under'] is not None
        d.polygon(poly, fill=col, outline=(0, 0, 0) if und else (190, 190, 190), width=2 if und else 1)
        cx, cy = sum(p[0] for p in poly) / 4, sum(p[1] for p in poly) / 4
        ink = 'black' if h is None or h < MAXH * 0.55 else 'white'
        t = f'{x},{z}'
        d.text((cx - d.textlength(t, font=FS) / 2, cy - 13), t, fill=ink, font=FS)
        t = '-' if h is None else f'{h:.1f}'.rstrip('0').rstrip('.')
        d.text((cx - d.textlength(t, font=FSB) / 2, cy), t, fill=ink, font=FSB)
    y = Hd - 76
    for i in range(0, MAXH + 1, 2):
        d.rectangle((20 + i * 24, y, 20 + i * 24 + 47, y + 18), fill=ramp(i / MAXH))
        d.text((20 + i * 24 + 2, y + 20), str(i), fill='black', font=FS)
    d.text((20, y + 40), "steps under the top (30 and over: darkest; '-': no side and nothing under it). "
           "Thick outline: a face looks down under the cell (its column ends in the air).", fill='black', font=FS)
    save(S, out)


def rowcut_picture(panels, axis, n, yaw, out, short):
    """A side elevation of row axis=n seen from the side this angle shows. panels: [(title, cells, game cells or
    None)]: the game's own panel first (grey, its foot), then each variant (tan to the foot, grey where the
    game's own sides still show, red tick at the game's 0-degree foot, black at the foot where a face looks
    down under the cell)."""
    f, r = camera(yaw)
    endon = abs(f[2] if axis == 'z' else f[0]) < 1e-3
    if endon:  # the row runs straight away from the camera (a diagonal yaw): draw it as from just short of it
        f, r = camera(yaw - 1)
    cs0 = panels[0][1]
    if axis == 'z':
        keys = sorted({c[0] for c in cs0 if c[1] == n})
        order = sorted(keys, key=lambda x: x * r[0])
        cellof = lambda a: (a, n)  # noqa: E731
        side = '+z' if f[2] < 0 else '-z'
        along = 'x'
    else:
        keys = sorted({c[1] for c in cs0 if c[0] == n})
        order = sorted(keys, key=lambda z: z * r[2])
        cellof = lambda a: (n, a)  # noqa: E731
        side = '+x' if f[0] < 0 else '-x'
        along = 'z'
    if not order:
        return False
    k = r[0] if axis == 'z' else r[2]
    full = sorted(range(min(order), max(order) + 1), key=lambda a: a * k)
    vals = []
    for _, cs, _g in panels:
        for a in full:
            e = cs.get(cellof(a))
            if e:
                vals += [e['top']] + [e[k] for k in ('foot', 'under', 'side') if e[k] is not None]
    lo, hi = min(vals), max(vals)
    lo, hi = 5 * (math.floor(lo) // 5) - 1, 5 * (math.ceil(hi) // 5 + 1)
    Wd, L, R, ph = MAXW, 50, 16, 250
    cw = (Wd - L - R) / len(full)
    sy = (ph - 46) / (hi - lo)
    S = Image.new('RGB', (Wd, 66 + len(panels) * (ph + 8)), 'white')
    d = ImageDraw.Draw(S)
    seen = f'seen end-on at {yaw}°, drawn from {side}' if endon else f'seen from {side} (the side {yaw}° shows)'
    d.text((6, 6), f'{short} {yaw}°: row {axis} = {n}, {seen}, {along} as on screen. '
           'Heights in steps.', fill='black', font=FT)
    d.text((6, 34), "Black: the cell's top. Grey: the game's own sides. Tan: the turned view's column, to its foot. "
           "Red tick: the game's own foot at 0°. Thick black foot: a face looks down under the cell.",
           fill='black', font=FS)
    for k, (title, cs, game) in enumerate(panels):
        Y0 = 56 + k * (ph + 8)

        def Y(h):
            return Y0 + 24 + (hi - h) * sy
        d.rectangle((L, Y0, Wd - R, Y0 + ph), outline=(170, 170, 170))
        for h in range(lo + 1, hi + 1, 5):
            d.line((L, Y(h), Wd - R, Y(h)), fill=(228, 228, 228))
            d.text((L - 6 - d.textlength(str(h), font=FS), Y(h) - 7), str(h), fill='black', font=FS)
        d.text((L + 6, Y0 + 4), title, fill='black', font=FN)
        for i, a in enumerate(full):
            x0, x1 = L + i * cw + 2, L + (i + 1) * cw - 2
            e = cs.get(cellof(a))
            t = str(a)
            d.text(((x0 + x1) / 2 - d.textlength(t, font=FS) / 2, Y0 + ph - 15), t, fill='black', font=FS)
            if not e:
                continue
            top = e['top']
            if game is None:
                if e['foot'] is not None:
                    d.rectangle((x0, Y(top), x1, Y(e['foot'])), fill=(120, 120, 120))
            else:
                if e['foot'] is not None:
                    d.rectangle((x0, Y(top), x1, Y(e['foot'])), fill=(214, 186, 140), outline=(120, 95, 60))
                if e['own'] is not None:
                    d.rectangle((x0 + 3, Y(top), x1 - 3, Y(e['own'])), fill=(120, 120, 120))
                g = game.get(cellof(a))
                if g and g['foot'] is not None:
                    d.line((x0 - 1, Y(g['foot']), x1 + 1, Y(g['foot'])), fill=(220, 0, 0), width=3)
            if e['under'] is not None and e['foot'] is not None and abs(e['under'] - e['foot']) < 0.05:
                d.line((x0, Y(e['foot']), x1, Y(e['foot'])), fill='black', width=4)
            d.line((x0, Y(top), x1, Y(top)), fill='black', width=3)
            if e['hang'] is not None and cw > 22:
                t = f"{e['hang']:.1f}".rstrip('0').rstrip('.')
                d.text(((x0 + x1) / 2 - d.textlength(t, font=FS) / 2, Y(top) - 14), t, fill=(60, 60, 60), font=FS)
    save(S, out)
    return True


def default_rows(cs):
    out = []
    for axis, i in (('z', 1), ('x', 0)):
        count = {}
        for c in cs:
            count[c[i]] = count.get(c[i], 0) + 1
        mid = (min(count) + max(count)) / 2
        out.append((axis, max(count, key=lambda k: (count[k], -abs(k - mid)))))
    return out


# ---------------------------------------------------------------- one map

def run_map(dat, a, variants, out, work):
    name = os.path.basename(dat)[:-4]
    short = name[:8]
    inp = decode_map(dat, work)
    raw = open(inp['bin'], 'rb').read()
    md = os.path.join(out, name)
    rd = os.path.join(work, 'run', name)
    os.makedirs(md, exist_ok=True), os.makedirs(rd, exist_ok=True)
    stock, ws = faces_of(raw, 0)
    tops = tops_of(stock)
    bottom = min(q[1] for p, _, _ in stock for q in p) / STEP
    game = analyse(stock, tops)
    info = {'map': name, 'variants': {}}
    floating = None
    for v in variants:
        ed = v['edits']
        if ed == 'auto':
            ed = user_edits(name, raw, a.bg, work) or '-'
        elif ed == 'none':
            ed = '-'
        vd = os.path.join(rd, v['name'])
        os.makedirs(vd, exist_ok=True)
        cmd = [v['exe'], '-c', inp['mask'], '-0', f'{vd}/new0.bin', '-H', f'{vd}/hide.txt', '-T', f'{vd}/turned.bin',
               inp['bin'], f'{vd}/new.bin', 'on', ed]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            sys.exit(f'{name} {v["name"]}: the generator failed: {r.stderr.strip()}')
        stats = r.stdout.strip()
        fl = int(stats.split(' floating ')[1].split()[0]) if ' floating ' in stats else 0
        floating = fl if floating is None else floating
        hide = {int(x) for x in open(f'{vd}/hide.txt').read().split()}
        nf, _ = faces_of(open(f'{vd}/new.bin', 'rb').read(), 1, ws)
        sf, _ = faces_of(raw, 0, ws, hide)
        v['cells'] = analyse(sf + nf, tops)
        if fl:  # a floating map's base: where the generator ends each cell's block (the user's base cuts applied)
            r = subprocess.run([v['exe'], '-c', inp['mask'], '-B', f'{vd}/base.txt', inp['bin'], f'{vd}/rec.bin', 'on', ed,
                                f'{vd}/shows.txt'], capture_output=True, text=True)
            base = {}
            if not r.returncode and os.path.exists(f'{vd}/base.txt'):
                for line in open(f'{vd}/base.txt'):
                    w = line.split()
                    if len(w) >= 7:
                        base[(int(w[0]), int(w[1]))] = float(w[6])
            for c, cut in base.items():
                e = v['cells'].get(c)
                if e and cut == cut and cut < e['top'] - 0.1:
                    e['base'] = cut
                    e['foot'], e['hang'] = cut, e['top'] - cut
            for f_ in ('rec.bin', 'shows.txt'):
                if os.path.exists(f'{vd}/{f_}'):
                    os.remove(f'{vd}/{f_}')
        v['floating'] = fl
        solid_file(v['cells'], fl, bottom, f'{vd}/solid.txt')
        info['variants'][v['name']] = {'generator': v['gen'], 'edits': ed if ed == '-' else os.path.relpath(ed, ROOT),
                                       'floating': fl, 'stats': stats}
        write_cells(v['cells'], os.path.join(md, f'cells-{v["name"]}.txt'), f'{name} {v["name"]}, the turned view')
    write_cells(game, os.path.join(md, 'cells-game.txt'), f'{name}, the game at 0 degrees')
    solid_file(game, floating, bottom, f'{rd}/solid-game.txt')
    frame = f'{rd}/frame.bin'
    with open(frame, 'wb') as o:
        o.write(raw)
        for v in variants:
            o.write(open(f'{rd}/{v["name"]}/new.bin', 'rb').read())
    env = dict(os.environ, CLEAN='1', NOIMG='1', CELLS='1', FRAME=frame)
    renders = {}

    def render(tagname, new0, newt, hide, solid, yaws):
        o = f'{rd}/r-{tagname}'
        cmd = [a.checker, inp['bin'], inp['rgba'], new0, newt, hide, o] + [str(y) for y in yaws]
        r = subprocess.run(cmd, capture_output=True, text=True, env=dict(env, SOLID=solid))
        if r.returncode:
            sys.exit(f'{name}: the renderer failed: {r.stderr.strip()[-400:]}')
        for line in r.stdout.splitlines():
            w = line.split()
            if w and w[0] == 'cam':
                renders[(tagname, int(w[2]))] = {'cmd': cmd, 'solid': solid, 'frame': frame, 'out': o, 'right': [float(x) for x in w[4:7]],
                                                 'up': [float(x) for x in w[8:11]], 'f': [float(x) for x in w[12:15]],
                                                 'scale': float(w[16]), 'cx0': float(w[18]), 'cy0': float(w[20])}
    render('game', '-', '-', '-', f'{rd}/solid-game.txt', [0])
    turned = [y for y in a.angles if y]
    for v in variants:
        if turned:
            vd = f'{rd}/{v["name"]}'
            render(v['name'], f'{vd}/new0.bin', f'{vd}/new.bin', f'{vd}/hide.txt', f'{vd}/solid.txt', turned)
    json.dump({f'{k[0]} {k[1]}': x for k, x in renders.items()}, open(os.path.join(md, 'renders.json'), 'w'), indent=1)

    rows = a.row or default_rows(tops)
    pics = {'labels': {}, 'sky': {}, 'depth': {}, 'rowcut': {}}
    # the game's 0 degrees, once
    o = f'{rd}/r-game'
    box = bbox([f'{o}-0-clean.ppm'])
    labels_picture(f'{o}-0-clean.ppm', f'{o}-0.cells', box, f'{md}/labels-game-0.jpg',
                   f'{short}  0°  the game (reference)', f'{md}/labels-game-0.json')
    sky_picture(f'{o}-0-sky.ppm', box, f'{md}/sky-game-0.jpg', f'{short}  0°  the game (reference)')
    depth_picture(game, 0, f'{md}/depth-game-0.jpg', f"{short}  0°  the game's own sides: steps each cell hangs under its top")
    pics['labels'][('game', 0)] = 'labels-game-0.jpg'
    pics['sky'][('game', 0)] = 'sky-game-0.jpg'
    pics['depth'][('game', 0)] = 'depth-game-0.jpg'
    for axis, n in rows:
        fn = f'rowcut-{axis}{n}-0.jpg'
        if rowcut_picture([("the game's own sides at 0° (reference)", game, None)], axis, n, 0, f'{md}/{fn}', short):
            pics['rowcut'][(f'{axis}{n}', 0)] = fn
    for yaw in turned:
        box = bbox([f'{rd}/r-{v["name"]}-{yaw}-clean.ppm' for v in variants])
        for v in variants:
            o = f'{rd}/r-{v["name"]}'
            t = f'{short}  {yaw}°  {v["name"]}'
            fn = f'labels-{v["name"]}-{yaw}'
            labels_picture(f'{o}-{yaw}-clean.ppm', f'{o}-{yaw}.cells', box, f'{md}/{fn}.jpg', t, f'{md}/{fn}.json')
            sky_picture(f'{o}-{yaw}-sky.ppm', box, f'{md}/sky-{v["name"]}-{yaw}.jpg', t)
            depth_picture(v['cells'], yaw, f'{md}/depth-{v["name"]}-{yaw}.jpg',
                          f'{short}  {yaw}°  {v["name"]}: steps each cell hangs under its top')
            pics['labels'][(v['name'], yaw)] = f'{fn}.jpg'
            pics['sky'][(v['name'], yaw)] = f'sky-{v["name"]}-{yaw}.jpg'
            pics['depth'][(v['name'], yaw)] = f'depth-{v["name"]}-{yaw}.jpg'
        for axis, n in rows:
            fn = f'rowcut-{axis}{n}-{yaw}.jpg'
            panels = [("the game's own sides at 0° (reference)", game, None)] + \
                     [(f'{v["name"]}, turned', v['cells'], game) for v in variants]
            if rowcut_picture(panels, axis, n, yaw, f'{md}/{fn}', short):
                pics['rowcut'][(f'{axis}{n}', yaw)] = fn
    info['rows'] = [f'{a_}={n}' for a_, n in rows]
    info['floating'] = floating
    json.dump(info, open(os.path.join(md, 'info.json'), 'w'), indent=1)
    return name, pics, info


def write_cells(cs, path, what):
    f = lambda v: 'nan' if v is None else f'{v:.2f}'  # noqa: E731
    with open(path, 'w') as o:
        o.write(f'# {what}. x z top foot hang under side own new base, in steps (tools/mapview/mapview.py analyse)\n')
        for (x, z), e in sorted(cs.items(), key=lambda kv: (kv[0][1], kv[0][0])):
            o.write(f"{x} {z} {f(e['top'])} {f(e['foot'])} {f(e['hang'])} {f(e['under'])} {f(e['side'])} "
                    f"{f(e['own'])} {f(e['new'])} {f(e['base'])}\n")


# ---------------------------------------------------------------- the page

def page(out, results, variants, angles, say):
    turned = [y for y in angles if y]
    vn = [v['name'] for v in variants]
    e = html.escape
    h = ['<!DOCTYPE html><html><head><meta charset="utf-8"><title>mapview</title><style>',
         'body{font-family:sans-serif;margin:16px;max-width:1700px} img{max-width:100%;display:block}',
         'table{border-collapse:collapse;width:100%} td{vertical-align:top;padding:3px}',
         'h2{margin-top:28px;border-bottom:1px solid #999} h3{margin:18px 0 4px} p{margin:4px 0}</style></head><body>',
         f'<p><b>{e(say)}</b></p>', '<p>Variants: ' + '; '.join(
             f'<b>{e(v["name"])}</b>: generator {e(os.path.relpath(v["gen"], ROOT))}, edits {e(v["edits_say"])}' for v in variants) + '.</p>',
         '<p>Made by <code>tools/mapview/mapview.sh</code> (ticket 62). Each turned angle shows the variants side by side; '
         "the game's own 0° is shown once per map as the reference. Cells are named x,z as the game's grid has them.</p>"]
    kinds = [('labels', 'Coordinates: each visible top labelled with its cell x,z'),
             ('rowcut', 'Row cuts: each cell\'s top and foot, the game\'s own sides against each variant'),
             ('depth', 'Depth: how far each column hangs under its top, top-down, turned as the render is'),
             ('sky', 'Two-colour sky: blue past or under the island (fine), red through a solid; '
                     'red tint: a face with nothing behind it')]
    for name, pics, info in results:
        h.append(f'<h2>{e(name)}</h2><p>{"Floating" if info["floating"] else "Ground"} map (the generator\'s own '
                 f'answer). Row cuts: {e(", ".join(info["rows"]))}. Numbers: <a href="{e(name)}/cells-game.txt">'
                 'cells-game.txt</a>' + ''.join(f', <a href="{e(name)}/cells-{e(v)}.txt">cells-{e(v)}.txt</a>' for v in vn) + '.</p>')
        for kind, title in kinds:
            h.append(f'<h3>{e(title)}</h3>')
            if kind == 'rowcut':
                for (row, yaw), fn in sorted(pics[kind].items(), key=lambda kv: (kv[0][0], kv[0][1])):
                    h.append(f'<p>row {e(row)}, {yaw}°</p><img src="{e(name)}/{e(fn)}" alt="">')
                continue
            ref = pics[kind].get(('game', 0))
            if ref:
                h.append(f'<p>0°, the game (reference)</p><img src="{e(name)}/{e(ref)}" alt="" style="max-width:60%">')
            for yaw in turned:
                cells = ''.join(f'<td style="width:{100 / len(vn):.2f}%"><p>{yaw}°, {e(v)}</p>'
                                f'<img src="{e(name)}/{e(pics[kind][(v, yaw)])}" alt=""></td>' for v in vn)
                h.append(f'<table><tr>{cells}</tr></table>')
    h.append('</body></html>')
    open(os.path.join(out, 'index.html'), 'w', encoding='utf-8').write('\n'.join(h) + '\n')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split('\n', 1)[1])
    ap.add_argument('maps', nargs='+', help='map files (.dat) or names')
    ap.add_argument('--angles', default='45,90,135,180,225,270,315',
                    help='yaws in whole degrees, any (ADR 0007), default the Quarter Angles and the diagonals; '
                         '0 adds nothing: the game\'s 0° is always shown')
    ap.add_argument('--var', action='append', default=[], metavar='NAME=GENDIR[:EDITS]',
                    help='a variant (repeatable); default today=mod/src:auto')
    ap.add_argument('--row', action='append', default=[], metavar='z=N|x=N', help='a row to cut (repeatable)')
    ap.add_argument('--out', default=None, help='where the page goes (default WORK/page)')
    ap.add_argument('--work', default=os.path.join(ROOT, 'analysis', 'mapview'), help='builds, decoded maps, renders')
    ap.add_argument('--say', default=None, help="the page's first line: what is shown or tested")
    ap.add_argument('--bg', default=None, help="the game's Data/bg (default: found in the Steam libraries)")
    a = ap.parse_args()
    try:
        a.angles = sorted({int(x) % 360 for x in a.angles.split(',') if x.strip()})
    except ValueError:
        ap.error(f'--angles {a.angles}: whole degrees, comma-separated')
    rows = []
    for r in a.row:
        k, _, n = r.partition('=')
        if k not in ('x', 'z') or not n.lstrip('-').isdigit():
            ap.error(f'--row {r}: give z=N or x=N')
        rows.append((k, int(n)))
    a.row = rows
    a.bg = a.bg or default_bg()
    work = os.path.abspath(a.work)
    out = os.path.abspath(a.out or os.path.join(work, 'page'))
    os.makedirs(out, exist_ok=True)
    variants = []
    for s in a.var or ['today=mod/src:auto']:
        nm, _, rest = s.partition('=')
        gen, _, ed = rest.partition(':')
        gen = os.path.abspath(os.path.join(ROOT, gen)) if not os.path.isabs(gen) else gen
        ed = ed or 'auto'
        if ed not in ('auto', 'none'):
            ed = os.path.abspath(ed)
        if not nm or not nm.replace('-', '').replace('_', '').isalnum():
            ap.error(f'--var {s}: NAME must be letters, digits, - or _')
        variants.append({'name': nm, 'gen': gen, 'edits': ed, 'exe': build_generator(gen, work),
                         'edits_say': {'auto': "the user's (mod/edits, read only)", 'none': 'none'}.get(ed, os.path.relpath(ed, ROOT))})
    a.checker = build_checker(work)
    dats = []
    for m in a.maps:
        p = m if m.endswith('.dat') else os.path.join(a.bg, m + '.dat')
        if not os.path.exists(p):
            sys.exit(f'no map file {p}')
        dats.append(p)
    results = []
    for p in dats:
        print('map', os.path.basename(p), flush=True)
        results.append(run_map(p, a, variants, out, work))
    say = a.say or (f'{", ".join(r[0] for r in results)}: the game at 0° (reference) and '
                    f'{", ".join(f"{y}°" for y in a.angles if y) or "no turned angle"} for '
                    f'{", ".join(v["name"] for v in variants)}, in four kinds of picture.')
    page(out, results, variants, a.angles, say)
    print('page:', os.path.join(out, 'index.html'))


if __name__ == '__main__':
    main()
