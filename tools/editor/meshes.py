#!/usr/bin/env python3
"""Which battle map files share a mesh, and which edits file each mesh has (ticket 19, slice 4).

The mod tells meshes apart by their key: vertex count and hs_mesh_sum, an FNV-1a hash
of 64 sampled positions (mod/src/hidden_sides.c). Variants of a map (_t00, _t20, ...)
often keep the mesh and change only the atlas (colours, season) or a few UVs. They
share one edits file, because an edit names tiles by where they sit, never by
texture: each variant then shows its own version of the painted tiles.

The same map can also come as several meshes (ticket 24): two files whose floats
differ in the last bits, or a battlefield whose later version changes a few cells
(bg000_05 and bg000_52, or a map's day and night when those differ). Those share
one edits file too. Which meshes are one map is listed by hand in same-maps.txt,
beside this script; `similar` suggests the list by matching the meshes' triangles.
A file belongs to the map of its first mesh line. The files in mod/edits are never
rewritten or removed for the list: `export` writes the copies the game reads (make
install, tools/package.sh), one per map with one mesh line per mesh of the map, so a
change to the list reaches every file at the next install. A map with several files
(painted apart before the list joined them) gets them merged: the main file (of the
first mesh the list names that has one) wins a tile painted in both, the done mark
is kept if any has it, and the holes notes are joined. On a mesh with a few cells changed, a
painted tile that the mesh doesn't have is skipped (counted as missed).

The key is only safe if no two meshes with different geometry share it. The survey
checks that by hashing every position and normal of each file (the geometry); two
files under one key with different geometry are a clash, and the key would have to
be widened in hs_mesh_sum, the hook and the editor together.

  meshes.py groups   one line per mesh shared by more than one file
  meshes.py similar  pairs of meshes of the same size that share most of their triangles
                     (rounded to 0.01), best first: what same-maps.txt is made from
  meshes.py check    exit 1 if a key clashes, an edits file is malformed or names no
                     known mesh, or same-maps.txt is wrong. Maps with several files are
                     noted: they are merged.
                     Each file is also applied, as `export` writes it, by the generator
                     itself (tools/hstest, the mod's own parser and code) to the first
                     map file of each mesh of its map; painted tiles that find no new
                     face are reported, but don't fail the check. make install and
                     tools/package.sh run it first.
  meshes.py export DIR [--crlf]
                     write one edits file per map into DIR (never mod/edits) as the game
                     reads it: one mesh line per mesh of the map (same-maps.txt), and the
                     map's files merged; story rooms left out, and story-rooms.txt.
                     Also a cut-out mask per mesh that needs one (tickets 34 and 46, below).
  meshes.py floating list the meshes the generator finds floating (ticket 34)
  meshes.py cutout MAP OUT.bin
                     write one map file's cut-out mask

Not every map file is a Battle's map (ticket 23): not-battles.txt, beside this script, lists
by hand the cutscene stages, small rooms and test maps, each with why. The editor's map list
hides them unless "show all" is on; the mod and the export don't look at it.

Story rooms (ticket 40) are found in the map files themselves: a file that carries a painted
picture of the whole scene (bgNNN_XX_p00, ticket 33; the 38 bg2xx files and bg009_03) is one,
and so is every mesh of its map. The game draws the picture over a stand-in mesh, so the mod
leaves them as the game draws them: `export` leaves their edits files out (mod/edits keeps them)
and writes story-rooms.txt, a mesh line per story-room mesh under a `story room` mark, which
tells the mod to build no Hidden Sides there. The editor doesn't list them at all (ticket 42).

Cut-out masks (tickets 34 and 46): the generator needs to know which texels of the map's atlas
the game cuts out (alpha 0), which the mod can't read in the game. On a floating map it closes
the island's base with faces only a turned view draws (ticket 34); elsewhere it gives a wall piece
a solid tile where the one it would take shows the sky through (ticket 46). So `export` writes,
for each mesh where the mask changes what the generator builds, cutout-COUNT-SUM.bin: one bit a
texel of the 2048x1024 atlas (mod/src/hidden_sides.h). Which meshes those are is asked of the
generator itself (tools/hstest, with the mesh's own mask: floating, pieces given a solid tile, or
wall feet taken down past an invisible top or an overhang, round 2's open_foot)
and cached in analysis/editor/cache/cutout.json, with the generator's source hash. Decoding the
atlas needs Pillow: run export with the editor's venv (make install does).

Options: --bg DIR (the game's Data/bg), --edits DIR (default mod/edits), --same FILE
(default same-maps.txt), --not-battles FILE (default not-battles.txt).
The survey decodes every map once and caches the keys in analysis/editor/cache/keys.json.
"""
import argparse
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'mapfile'))
from bgmap import BgMap  # noqa: E402

CACHE = os.path.join(ROOT, 'analysis', 'editor', 'cache')
EDITS = os.path.join(ROOT, 'mod', 'edits')
SAME = os.path.join(HERE, 'same-maps.txt')
NOT_BATTLES = os.path.join(HERE, 'not-battles.txt')
SIMILAR = 0.8  # `similar` lists pairs sharing at least this share of their triangles
DEFAULT_BG = os.path.expanduser('~/.local/share/Steam/steamapps/common/Tactics Ogre Reborn/Data/bg')
MAP_RE = re.compile(r'^bg\d{3}_[0-9A-F]{2}_.*\.dat$')  # battle maps (not bg_common.dat)
STORY_FILE = 'story-rooms.txt'  # written by export into the game's folder, never into mod/edits
# an edit line, roughly; the C has the last word: a tile (-x/-z, or +x/+z for a floating map's
# front faces, ticket 48), a cut of a floating map's base (base X Z K, ticket 48), or a sky map column's
# foot (foot X Z K, ticket 60)
EDIT_RE = re.compile(r'^([-+][xz] \S+ -?\d+ -?\d+ (side|top|rect)( |$)|(base|foot) -?\d+ -?\d+ -?\d+$)')


HSTEST_SRC = [os.path.join(ROOT, 'mod', 'src', 'hidden_sides.c'), os.path.join(ROOT, 'mod', 'src', 'hidden_sides.h'),
              os.path.join(ROOT, 'tools', 'hstest', 'hstest.c')]
ATLAS_W, ATLAS_H = 2048, 1024
_REV = bytes(int(f'{b:08b}'[::-1], 2) for b in range(256))  # bit order within a byte, reversed


def cutout_mask(m):
    """The map file's cut-out mask (ticket 34): bit x % 8 of byte (y * 2048 + x) / 8 is set where the
    atlas's alpha is under 128 (the atlases hold only 0 or 251..255). Needs Pillow."""
    from PIL import Image
    b, c = m.b, m.sections['C']
    i = b.find(b'btx', c, c + 0x10000)
    if i < 0:
        raise ValueError('no btx in the texture section')
    w, h = struct.unpack_from('<HH', b, i + 8)
    if b[i + 0x10] != 13 or (w, h) != (ATLAS_W, ATLAS_H):
        raise ValueError(f'atlas format {b[i + 0x10]} {w}x{h}, only BC7 2048x1024 is known')
    alpha = Image.frombytes('RGBA', (w, h), b[i + 0x60:i + 0x60 + w * h], 'bcn', 7).getchannel('A')
    # mode '1' packs 8 pixels a byte, the first in the high bit, 1 for white: white where cut out
    return alpha.point(lambda a: 255 if a < 128 else 0).convert('1').tobytes().translate(_REV)


def _mask_one(args):
    """(name, floating, pieces given a solid tile plus wall samples opened) for one map file, through
    tools/hstest with the file's own cut-out mask."""
    name, path, hstest = args
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        verts, mask = os.path.join(tmp, 'v.bin'), os.path.join(tmp, 'cutout.bin')
        m = BgMap(path)
        with open(verts, 'wb') as out:
            out.write(m.raw_vertices)
        with open(mask, 'wb') as out:
            out.write(cutout_mask(m))
        r = subprocess.run([hstest, '-c', mask, verts], capture_output=True, text=True)
    fl, see = re.search(r' floating (\d)', r.stdout), re.search(r' seethrough (\d+)', r.stdout)
    opened = re.search(r' opened (\d+)', r.stdout)
    if r.returncode or not fl or not see or not opened:
        raise SystemExit(f'hstest on {name}: {(r.stderr or r.stdout).strip()}')
    return name, fl[1] == '1', int(see[1]) + int(opened[1])  # ticket 46: both need the mask


def _mask_survey(bg, keys):
    """{mesh key: [floating, pieces given a solid tile or wall samples opened]}, asked of the generator on the first map
    file of each mesh with its own mask, and cached in cutout.json with the generator's source hash."""
    sys.path.insert(0, HERE)
    from serve import HSTEST, build_hstest, zig_path  # noqa: E402 (the editor builds hstest the same way)
    src = hashlib.sha1(b''.join(open(f, 'rb').read() for f in HSTEST_SRC)).hexdigest()[:16]
    cache_p = os.path.join(CACHE, 'cutout.json')
    try:
        cache = json.load(open(cache_p))
    except (OSError, ValueError):
        cache = {}
    if cache.get('src') != src:
        cache = {'src': src, 'keys': {}}
    groups = groups_of(keys)
    todo = [(names[0], os.path.join(bg, names[0] + '.dat')) for k, names in groups.items() if k not in cache['keys']]
    if todo:
        build_hstest(zig_path())
        print(f'asking the generator which of {len(todo)} meshes need a cut-out mask (once; cached in {cache_p})',
              flush=True)
        with ProcessPoolExecutor() as ex:
            for name, fl, see in ex.map(_mask_one, [(n, p, HSTEST) for n, p in todo]):
                cache['keys'][keys[name]['key']] = [fl, see]
        os.makedirs(CACHE, exist_ok=True)
        with open(cache_p + '.tmp', 'w') as f:
            json.dump(cache, f)
        os.replace(cache_p + '.tmp', cache_p)
    return cache['keys']


def floating_meshes(bg, keys):
    """{mesh key: its map files} for the meshes the generator finds floating (ticket 34)."""
    groups = groups_of(keys)
    return {k: groups[k] for k, (fl, see) in _mask_survey(bg, keys).items() if fl and k in groups}


def cutout_meshes(bg, keys):
    """{mesh key: its map files} for the meshes whose new faces the cut-out mask changes: the
    floating ones (ticket 34), and those where it gives a wall piece a solid tile or takes a wall's
    foot down (ticket 46)."""
    groups = groups_of(keys)
    return {k: groups[k] for k, (fl, see) in _mask_survey(bg, keys).items() if (fl or see) and k in groups}


def cutout_name(key):
    n, s = key.split()
    return f'cutout-{n}-{s}.bin'


def mesh_sum(raw, count):
    """hs_mesh_sum (mod/src/hidden_sides.c): FNV-1a over 64 sampled positions."""
    h = 2166136261
    for i in range(0, count, count // 64 + 1):
        for b in raw[36 * i:36 * i + 12]:
            h = ((h ^ b) * 16777619) & 0xffffffff
    return h


def key_of(raw):
    """The key the mod matches an edits file by: 'COUNT SUM', as in the file's mesh line."""
    n = len(raw) // 36
    return '%d %08x' % (n, mesh_sum(raw, n))


def _survey_one(path):
    m = BgMap(path)
    raw = m.raw_vertices
    geo = hashlib.sha1(b''.join(raw[36 * i:36 * i + 24] for i in range(len(raw) // 36))).hexdigest()
    return {'key': key_of(raw), 'geometry': geo[:16], 'picture': bool(m.pictures)}


def survey(bg):
    """{map name: {'key', 'geometry', 'picture'}} for every battle map in bg, cached by file size and
    time. picture: the file carries a painted picture of the scene (a story room's, ticket 40)."""
    os.makedirs(CACHE, exist_ok=True)
    cache_p = os.path.join(CACHE, 'keys.json')
    try:
        cache = json.load(open(cache_p))
    except (OSError, ValueError):
        cache = {}
    out, todo = {}, []
    for f in sorted(os.listdir(bg)):
        if not MAP_RE.match(f):
            continue
        st = os.stat(os.path.join(bg, f))
        stamp = '%d %d' % (st.st_size, st.st_mtime_ns)
        c = cache.get(f[:-4])
        if c and c.get('stamp') == stamp and 'picture' in c:
            out[f[:-4]] = c
        else:
            todo.append((f[:-4], stamp))
    if todo:
        print(f'reading the mesh keys of {len(todo)} map files (once; cached in {cache_p})', flush=True)
        with ProcessPoolExecutor() as ex:
            for (name, stamp), r in zip(todo, ex.map(_survey_one, [os.path.join(bg, n + '.dat') for n, _ in todo])):
                out[name] = dict(r, stamp=stamp)
        with open(cache_p + '.tmp', 'w') as f:
            json.dump(out, f)
        os.replace(cache_p + '.tmp', cache_p)
    return out


def groups_of(keys):
    """{key: [map names, sorted]}"""
    g = {}
    for name in sorted(keys):
        g.setdefault(keys[name]['key'], []).append(name)
    return g


def same_maps(path=SAME):
    """[[map names]], one list per line of same-maps.txt: each names one map file per mesh."""
    out = []
    if os.path.exists(path):
        for line in open(path, encoding='utf-8'):
            names = line.split('#')[0].split()
            if names:
                out.append(names)
    return out


def families(keys, same):
    """{key: [keys of the same map, its own included]}: one key for a mesh listed nowhere.
    The keys are in the order same-maps.txt names them; a name it doesn't know is left out
    (`check` reports it)."""
    fam = {k['key']: [k['key']] for k in keys.values()}
    for names in same:
        ks = list(dict.fromkeys(keys[n]['key'] for n in names if n in keys))
        for k in ks:
            fam[k] = ks
    return fam


def not_battles(path=NOT_BATTLES):
    """{map name: why}, from not-battles.txt: the maps that are not a Battle's (ticket 23)."""
    out = {}
    if os.path.exists(path):
        for line in open(path, encoding='utf-8'):
            names, _, why = line.partition('#')
            for n in names.split():
                out[n] = why.strip()
    return out


def hidden_maps(keys, fam, nb):
    """{the map's first mesh key: why} for every map that not-battles.txt names a file of.
    A name hides the whole map: its variants and its other meshes (same-maps.txt)."""
    return {fam[keys[n]['key']][0]: why for n, why in nb.items() if n in keys}


def story_rooms(keys, fam):
    """{mesh key: [its map files]} for every mesh of a story room (ticket 40): a map one of whose files
    carries a painted picture of the scene. The game draws the picture over a stand-in mesh, so the
    mod builds no Hidden Sides there and applies no painted tiles."""
    pic = {keys[n]['key'] for n in keys if keys[n]['picture']}
    out = {}
    for n in sorted(keys):
        k = keys[n]['key']
        if any(f in pic for f in fam[k]):
            out.setdefault(k, []).append(n)
    return out


def story_problems(keys, story):
    """A story room's map with a file that carries no picture: a battle map would lose its Hidden Sides."""
    out = []
    for k, names in story.items():
        plain = [n for n in names if not keys[n]['picture']]
        if plain:
            out.append(f'mesh {k} is a story room\'s (a file of its map carries a painted picture), but '
                       f'{" ".join(plain)} carries none: the mod would build it no Hidden Sides')
    return out


def same_problems(keys, same):
    """What `check` refuses in same-maps.txt."""
    out, seen = [], {}
    for i, names in enumerate(same, 1):
        for n in names:
            if n not in keys:
                out.append(f'same-maps.txt line {i}: no map file {n}')
        ks = [keys[n]['key'] for n in names if n in keys]
        if len(set(ks)) < len(ks):
            out.append(f'same-maps.txt line {i}: two of its map files have one mesh already; name one of them')
        if len(set(ks)) < 2 and len(ks) == len(names):
            out.append(f'same-maps.txt line {i}: names fewer than two meshes')
        for k in ks:
            if k in seen and seen[k] != i:
                out.append(f'same-maps.txt line {i}: mesh {k} is on line {seen[k]} too')
            seen[k] = i
    return out


def _triangles(path):
    """The mesh's triangles, as a multiset of their corners rounded to 0.01 (any vertex order)."""
    from collections import Counter
    m = BgMap(path)
    raw = m.raw_vertices
    pos = [tuple(round(x * 100) for x in struct.unpack_from('<3f', raw, 36 * i)) for i in range(len(raw) // 36)]
    return (m.width, m.depth), Counter(tuple(sorted(pos[i:i + 3])) for i in range(0, len(pos) - 2, 3))


def similar(bg, keys):
    """[(share, name, name)] for meshes of the same size whose triangles are mostly the same,
    best first: share is the triangles both have over the triangles either has. One map
    file per mesh is named. Cached in analysis/editor/cache/similar.json."""
    groups = groups_of(keys)
    names = [ns[0] for ns in groups.values()]
    stamp = hashlib.sha1(' '.join(sorted(groups)).encode()).hexdigest()
    cache_p = os.path.join(CACHE, 'similar.json')
    try:
        c = json.load(open(cache_p))
        if c['stamp'] == stamp and c['min'] == SIMILAR:
            return [tuple(p) for p in c['pairs']]
    except (OSError, ValueError, KeyError):
        pass
    print(f'matching the triangles of {len(names)} meshes (once; cached in {cache_p})', flush=True)
    with ProcessPoolExecutor() as ex:
        tris = dict(zip(names, ex.map(_triangles, [os.path.join(bg, n + '.dat') for n in names])))
    by_size = {}
    for n in names:
        by_size.setdefault(tris[n][0], []).append(n)
    pairs = []
    for ns in by_size.values():
        for i, a in enumerate(ns):
            for b in ns[i + 1:]:
                ta, tb = tris[a][1], tris[b][1]
                share = sum((ta & tb).values()) / sum((ta | tb).values())
                if share >= SIMILAR:
                    pairs.append((round(share, 4), a, b))
    pairs.sort(key=lambda p: (-p[0], p[1], p[2]))
    with open(cache_p + '.tmp', 'w') as f:
        json.dump({'stamp': stamp, 'min': SIMILAR, 'pairs': pairs}, f)
    os.replace(cache_p + '.tmp', cache_p)
    return pairs


def clashes(keys, groups):
    """Keys shared by files whose geometry differs: the mod could not tell those meshes apart."""
    return {k: names for k, names in groups.items() if len({keys[n]['geometry'] for n in names}) > 1}


def read_edits(text):
    """([keys its mesh lines name], edit lines, done, holes, first bad line or 0), as hs_parse_edits
    reads the file. holes is None, or the user's note on what is broken ('' when they gave none)."""
    keys, n, done, holes, bad = [], 0, False, None, 0
    for i, line in enumerate(text.splitlines(), 1):
        t = ' '.join(line.split('#')[0].split())
        if not t:
            continue
        if t.startswith('mesh '):
            p = t.split()
            if len(p) == 3 and p[1].isdigit() and re.fullmatch(r'[0-9a-fA-F]{1,8}', p[2]):
                keys.append('%d %08x' % (int(p[1]), int(p[2], 16)))
            else:
                bad = bad or i
        elif t == 'done':
            done = True
        elif t == 'holes' or t.startswith('holes '):
            holes = t[6:]
        elif EDIT_RE.match(t):
            n += 1
        else:
            bad = bad or i
    return keys, n, done, holes, bad


def edit_files(edits_dir=EDITS):
    """{file name: {'keys', 'key', 'edits', 'done', 'holes', 'bad'}} for every edits file. key is
    its first mesh line's, which says whose map the file is."""
    out = {}
    if os.path.isdir(edits_dir):
        for f in sorted(os.listdir(edits_dir)):
            if f.endswith('.txt'):
                ks, n, done, holes, bad = read_edits(open(os.path.join(edits_dir, f), encoding='utf-8').read())
                out[f] = {'keys': ks, 'key': ks[0] if ks else None, 'edits': n, 'done': done, 'holes': holes,
                          'bad': bad}
    return out


def files_by_key(files):
    """{key: [file names]}, by the file's first mesh line (one with none is under None). Its other
    mesh lines don't count: same-maps.txt says which meshes it serves."""
    out = {}
    for f, e in files.items():
        out.setdefault(e['key'], []).append(f)
    return out


def family_files(fam, by_key, key):
    """The edits files of the map with this mesh: any whose first mesh line names one of its meshes.
    The main one first: of the first mesh same-maps.txt names that has a file."""
    return [f for k in fam[key] for f in sorted(by_key.get(k, []))]


def problems(keys, groups, files, same=(), nb=None):
    """Everything `check` refuses, one line each."""
    out = same_problems(keys, same) + story_problems(keys, story_rooms(keys, families(keys, same)))
    out += [f'not-battles.txt: no map file {n}' for n in (nb or {}) if n not in keys]
    for k, names in clashes(keys, groups).items():
        out.append(f'key {k} is shared by different meshes: {" ".join(names)}')
    for f, e in files.items():
        if e['bad']:
            out.append(f'{f} line {e["bad"]} is not an edit')
        if not e['keys']:
            out.append(f'{f} has no mesh line: the mod never applies it')
        for k in e['keys']:
            if k not in groups:
                out.append(f'{f} names mesh {k}, which no map file has')
    return out


def merges(keys, same, files):
    """Notes on maps with several edits files, which export merges."""
    return [f'{" ".join(fs[1:])} merged into {main} (one map): {main} wins a tile both paint'
            for main, fs in by_map(keys, same, files) if len(fs) > 1]


def merged(texts, fam):
    """The game's file for one map from its edits files' texts, main file first: one mesh line per
    mesh of the map where the main file's first was, its other lines as they are, and the other
    files' tiles that the main file doesn't paint. In a file a later line for a tile wins (as in
    hs_parse_edits); across files the earlier file wins. done if any file has it; holes notes joined."""
    keys = read_edits(texts[0])[0]
    mesh = ['mesh %d %s' % (int(k.split()[0]), k.split()[1]) for k in fam.get(keys[0], [keys[0]])] if keys else []
    # what a line is about: a tile (direction, plane, cell, step), or a cell of the base (its base or foot line)
    tile = lambda t: ('cell ' + ' '.join(t.split()[1:3])) if t.startswith(('base ', 'foot ')) else ' '.join(t.split()[:4])  # noqa: E731
    out, put, done, holes = [], False, False, []
    for line in texts[0].split('\n'):
        t = ' '.join(line.split('#')[0].split())
        if t.startswith('mesh '):
            if not put:
                out += mesh
                put = True
            continue
        if t == 'done':
            done = True
        elif t == 'holes' or t.startswith('holes '):
            holes.append(t[6:])
            continue
        out.append(line)
    seen = {tile(t) for t in (' '.join(x.split('#')[0].split()) for x in texts[0].split('\n')) if EDIT_RE.match(t)}
    more = {}
    for text in texts[1:]:
        before = dict(more)
        for line in text.split('\n'):
            t = ' '.join(line.split('#')[0].split())
            if t == 'done':
                done = True
            elif t == 'holes' or t.startswith('holes '):
                holes.append(t[6:])
            elif EDIT_RE.match(t) and tile(t) not in seen and tile(t) not in before:
                more[tile(t)] = t
    while out and not out[-1].strip():
        out.pop()
    marks = (['done'] if done and 'done' not in (' '.join(x.split()) for x in out) else []) + \
        (['holes' + (' ' + '; '.join(h for h in holes if h) if any(holes) else '')] if holes else [])
    at = max((i + 1 for i, x in enumerate(out) if x.startswith('mesh ')), default=len(out))
    out[at:at] = marks
    return '\n'.join(out + list(more.values())) + '\n'


def by_map(keys, same, files):
    """[(main file, [its map's files, main first])] for every map with edits files."""
    fam, by_key = families(keys, same), files_by_key(files)
    out, seen = [], set()
    for f, e in files.items():
        if f in seen:
            continue
        fs = family_files(fam, by_key, e['key']) if e['key'] in fam else [f]
        seen.update(fs)
        out.append((fs[0], fs))
    return out


def battle_maps(keys, same, files):
    """by_map without the story rooms' maps, and [the story rooms' edits files] apart (ticket 40)."""
    story = story_rooms(keys, families(keys, same))
    maps, left = [], []
    for main, fs in by_map(keys, same, files):
        if files[main]['key'] in story:
            left += fs
        else:
            maps.append((main, fs))
    return maps, left


def story_text(keys, same):
    """story-rooms.txt as the game reads it: the `story room` mark, then a mesh line per story-room
    mesh, naming its map files in a comment."""
    story = story_rooms(keys, families(keys, same))
    lines = ['# Story rooms (ticket 40), written by tools/editor/meshes.py export. Each mesh below is a map',
             '# whose files carry a painted picture of the scene (_p00), which the game draws over a stand-in',
             '# mesh. The mod builds no Hidden Sides there and applies no painted tiles: the game draws these',
             '# rooms as it does without the mod.',
             'story room']
    for k, names in sorted(story.items(), key=lambda kv: kv[1][0]):
        lines.append('mesh %d %s  # %s' % (int(k.split()[0]), k.split()[1], ' '.join(names)))
    return '\n'.join(lines) + '\n', len(story)


def export(keys, same, edits_dir, dst, crlf=False, bg=DEFAULT_BG):
    """Writes one edits file per map into dst as the game reads it (merged), leaving out the story
    rooms, story-rooms.txt, and a cut-out mask per mesh that needs one (cutout_meshes; story rooms
    left out). Returns (maps written, story-room meshes, edits files left out, [masks written, by the
    mesh's first map file])."""
    d = os.path.realpath(dst)
    if any(d == os.path.realpath(e) or d.startswith(os.path.realpath(e) + os.sep) for e in (edits_dir, EDITS)):
        raise SystemExit(f'export: {dst} is the edits folder; the painted files are never rewritten')
    fam = families(keys, same)
    os.makedirs(dst, exist_ok=True)
    maps, left = battle_maps(keys, same, edit_files(edits_dir))
    nl = '\r\n' if crlf else '\n'
    for main, fs in maps:
        text = merged([open(os.path.join(edits_dir, f), encoding='utf-8').read() for f in fs], fam)
        with open(os.path.join(dst, main), 'w', encoding='utf-8', newline=nl) as out:
            out.write(text.replace('\r\n', '\n'))
    text, n = story_text(keys, same)
    with open(os.path.join(dst, STORY_FILE), 'w', encoding='utf-8', newline=nl) as out:
        out.write(text)
    story = story_rooms(keys, fam)
    masks = []
    for k, names in sorted(cutout_meshes(bg, keys).items(), key=lambda kv: kv[1][0]):
        if k in story:
            continue
        mask = cutout_mask(BgMap(os.path.join(bg, names[0] + '.dat')))
        for other in names[1:]:  # variants of one mesh can have their own atlas
            if cutout_mask(BgMap(os.path.join(bg, other + '.dat'))) != mask:
                print(f'note: {other} cuts out other texels than {names[0]} (same mesh {k}); the mask is '
                      f'{names[0]}\'s', flush=True)
        with open(os.path.join(dst, cutout_name(k)), 'wb') as out:
            out.write(mask)
        masks.append(names[0])
    return len(maps), n, left, masks


def applied(bg, keys, groups, files, edits_dir, same=()):
    """Runs each edits file, as exported for the game, through the generator (tools/hstest) on
    each mesh of its map: (problems, notes)."""
    sys.path.insert(0, HERE)
    from serve import HSTEST, build_hstest, zig_path  # noqa: E402 (the editor builds hstest the same way)
    build_hstest(zig_path())
    fam = families(keys, same)
    bad, notes = [], []
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        for main, fs in battle_maps(keys, same, files)[0]:
            if any(files[f]['bad'] or files[f]['key'] not in groups for f in fs):
                continue  # already reported
            p = os.path.join(tmp, main)
            with open(p, 'w', encoding='utf-8') as out:
                out.write(merged([open(os.path.join(edits_dir, f), encoding='utf-8').read() for f in fs], fam))
            for k in fam[files[main]['key']]:
                r = _apply(bg, groups[k][0], p, HSTEST)
                (bad if r[0] else notes).append(f'{main}: ' + r[1])
    return bad, notes


def _apply(bg, name, edits_p, hstest):
    """(failed, what happened) for one edits file on one map file, through tools/hstest."""
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        verts, new = os.path.join(tmp, 'v.bin'), os.path.join(tmp, 'n.bin')
        with open(verts, 'wb') as out:
            out.write(BgMap(os.path.join(bg, name + '.dat')).raw_vertices)
        r = subprocess.run([hstest, verts, new, "on", edits_p], capture_output=True, text=True)
    m = re.search(r'edits (\d+) applied (\d+) missed (\d+)(?: cuts (\d+))?', r.stdout)
    if r.returncode or not m:
        return True, f'the generator refuses it: {(r.stderr or r.stdout).strip()}'
    if r.stderr.strip():
        return True, r.stderr.strip()
    cuts = int(m[4] or 0)  # tickets 48, 60: cuts of a floating map's base (and feet of the sky maps' columns), counted apart
    return False, f'{int(m[2]) - cuts} painted tiles' + (f' and {cuts} cut or deepened blocks of the base' if cuts else '') + \
        f' applied on {name}' + (f', {m[3]} found no new face' if int(m[3]) else '')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('what', choices=['groups', 'similar', 'check', 'holes', 'export', 'floating', 'cutout'])
    ap.add_argument('dir', nargs='?', help='export: the folder to write into; cutout: the map file')
    ap.add_argument('out', nargs='?', help='cutout: the mask file to write')
    ap.add_argument('--crlf', action='store_true', help='export: Windows line endings')
    ap.add_argument('--bg', default=DEFAULT_BG)
    ap.add_argument('--edits', default=EDITS)
    ap.add_argument('--same', default=SAME)
    ap.add_argument('--not-battles', default=NOT_BATTLES)
    a = ap.parse_args()
    keys = survey(a.bg)
    groups = groups_of(keys)
    same = same_maps(a.same)
    if a.what == 'groups':
        for k, names in groups.items():
            if len(names) > 1:
                print(k, ' '.join(names))
        return 0
    if a.what == 'similar':
        listed = {n for names in same for n in names}
        for share, x, y in similar(a.bg, keys):
            mark = ' (in same-maps.txt)' if x in listed and y in listed else ''
            print(f'{share:.4f} {x} {y}{mark}')
        return 0
    if a.what == 'export':
        if not a.dir:
            ap.error('export needs a folder')
        n, story, left, masks = export(keys, same, a.edits, a.dir, a.crlf, a.bg)
        print(f'exported {n} maps\' edits files to {a.dir}, and {STORY_FILE} ({story} story-room meshes, '
              f'drawn as the game draws them; left out: {" ".join(left) or "nothing"}), and the cut-out masks of '
              f'{len(masks)} meshes ({" ".join(masks) or "none"})')
        return 0
    if a.what == 'floating':
        fl = floating_meshes(a.bg, keys)
        for k, names in sorted(fl.items(), key=lambda kv: kv[1][0]):
            print(k, ' '.join(names))
        print(f'{len(fl)} of {len(groups)} meshes float')
        return 0
    if a.what == 'cutout':
        if not a.dir or not a.out:
            ap.error('cutout needs a map file and an output file')
        with open(a.out, 'wb') as f:
            f.write(cutout_mask(BgMap(os.path.join(a.bg, a.dir + '.dat') if not a.dir.endswith('.dat') else a.dir)))
        return 0
    files = edit_files(a.edits)
    if a.what == 'holes':
        flagged = {f: e for f, e in files.items() if e['holes'] is not None}
        for f, e in flagged.items():
            names = [n for k in e['keys'] for n in groups.get(k, [])] or ['(no map file has this mesh)']
            print(f, '|', ' '.join(names), '|', e['holes'] or '(no note)')
        print(f'{len(flagged)} meshes marked as having holes or missing pieces')
        return 0
    nb = not_battles(a.not_battles)
    bad = problems(keys, groups, files, same, nb)
    more, notes = applied(a.bg, keys, groups, files, a.edits, same)
    bad += more
    notes += merges(keys, same, files)
    story = story_rooms(keys, families(keys, same))
    left = battle_maps(keys, same, files)[1]
    notes.append(f'story rooms (ticket 40): {len(story)} meshes, {sum(len(n) for n in story.values())} map files; '
                 f'their edits files are kept but left out of the export: {" ".join(left) or "none"}')
    shared = sum(1 for n in groups.values() if len(n) > 1)
    print(f'{len(keys)} map files, {len(groups)} meshes ({shared} shared by variants), '
          f'{len(clashes(keys, groups))} key clashes, {len(same)} maps with several meshes, '
          f'{len(hidden_maps(keys, families(keys, same), nb))} not battles; {len(files)} edits files, '
          f'{sum(1 for e in files.values() if e["done"])} marked done, '
          f'{sum(1 for e in files.values() if e["holes"] is not None)} marked with holes')
    for line in notes:
        print(' ', line)
    for line in bad:
        print('problem:', line)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
