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
one edits file too, which names each of their meshes on its own mesh line. Which
meshes are one map is listed by hand in same-maps.txt, beside this script; `similar`
suggests the list by matching the meshes' triangles. On a mesh with a few cells
changed, a painted tile that the mesh doesn't have is skipped (counted as missed).

The key is only safe if no two meshes with different geometry share it. The survey
checks that by hashing every position and normal of each file (the geometry); two
files under one key with different geometry are a clash, and the key would have to
be widened in hs_mesh_sum, the hook and the editor together.

  meshes.py groups   one line per mesh shared by more than one file
  meshes.py similar  pairs of meshes of the same size that share most of their triangles
                     (rounded to 0.01), best first: what same-maps.txt is made from
  meshes.py check    exit 1 if a key clashes, an edits file is malformed, names no
                     known mesh, or two edits files name one mesh or one map (the mod
                     would take whichever it finds first), or same-maps.txt is wrong. Each file that names a known mesh is
                     also applied by the generator itself (tools/hstest, the mod's own
                     parser and code) to the first map file of that mesh; painted tiles
                     that find no new face are reported, but don't fail the check.
                     tools/package.sh runs it before a release.

Options: --bg DIR (the game's Data/bg), --edits DIR (default mod/edits), --same FILE
(default same-maps.txt).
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
SIMILAR = 0.8  # `similar` lists pairs sharing at least this share of their triangles
DEFAULT_BG = os.path.expanduser('~/.local/share/Steam/steamapps/common/Tactics Ogre Reborn/Data/bg')
MAP_RE = re.compile(r'^bg\d{3}_[0-9A-F]{2}_.*\.dat$')  # battle maps (not bg_common.dat)
EDIT_RE = re.compile(r'^-[xz] \S+ -?\d+ -?\d+ (side|top|rect)( |$)')  # an edit line, roughly; the C has the last word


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
    raw = BgMap(path).raw_vertices
    geo = hashlib.sha1(b''.join(raw[36 * i:36 * i + 24] for i in range(len(raw) // 36))).hexdigest()
    return {'key': key_of(raw), 'geometry': geo[:16]}


def survey(bg):
    """{map name: {'key', 'geometry'}} for every battle map in bg, cached by file size and time."""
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
        if c and c.get('stamp') == stamp:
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
    """{file name: {'keys', 'edits', 'done', 'holes', 'bad'}} for every edits file."""
    out = {}
    if os.path.isdir(edits_dir):
        for f in sorted(os.listdir(edits_dir)):
            if f.endswith('.txt'):
                ks, n, done, holes, bad = read_edits(open(os.path.join(edits_dir, f), encoding='utf-8').read())
                out[f] = {'keys': ks, 'edits': n, 'done': done, 'holes': holes, 'bad': bad}
    return out


def files_by_key(files):
    """{key: [file names]}: a file is under each key it names (one with no mesh line is under None)"""
    out = {}
    for f, e in files.items():
        for k in dict.fromkeys(e['keys'] or [None]):
            out.setdefault(k, []).append(f)
    return out


def family_files(fam, by_key, key):
    """The edits files of the map with this mesh: any that names one of its meshes."""
    return sorted({f for k in fam[key] for f in by_key.get(k, [])})


def problems(keys, groups, files, same=()):
    """Everything `check` refuses, one line each."""
    out = same_problems(keys, same)
    fam, by_key = families(keys, same), files_by_key(files)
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
    for k, fs in by_key.items():
        if k and len(fs) > 1:
            out.append(f'mesh {k} has {len(fs)} edits files ({" ".join(fs)}): the mod takes whichever it finds first')
    told = set()
    for k in fam:
        fs = family_files(fam, by_key, k)
        if len(fam[k]) > 1 and len(fs) > 1 and tuple(fs) not in told:
            told.add(tuple(fs))
            out.append(f'{" ".join(fs)} are edits files of one map ({" ".join(groups[j][0] for j in fam[k])}, '
                       'same-maps.txt): merge them into one')
    return out


def unshared(keys, groups, files, same):
    """Notes on edits files that don't name every mesh of their map yet: the mod applies them to
    the meshes they name only. The editor adds the rest when the file is next saved."""
    fam, out = families(keys, same), []
    for f, e in files.items():
        missing = sorted({j for k in e['keys'] if k in fam for j in fam[k]} - set(e['keys']))
        if missing:
            out.append(f'{f} is not yet shared with {" ".join(groups[j][0] for j in missing)} (the same map): '
                       'open it in the editor and save')
    return out


def applied(bg, keys, groups, files, edits_dir):
    """Runs each edits file through the generator (tools/hstest) on its mesh: (problems, notes)."""
    sys.path.insert(0, HERE)
    from serve import HSTEST, build_hstest, zig_path  # noqa: E402 (the editor builds hstest the same way)
    build_hstest(zig_path())
    bad, notes = [], []
    for f, e in files.items():
        if e['bad']:
            continue  # already reported
        for k in e['keys']:
            if k in groups:  # else already reported
                r = _apply(bg, groups[k][0], os.path.join(edits_dir, f), HSTEST)
                (bad if r[0] else notes).append(f'{f}: ' + r[1])
    return bad, notes


def _apply(bg, name, edits_p, hstest):
    """(failed, what happened) for one edits file on one map file, through tools/hstest."""
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        verts, new = os.path.join(tmp, 'v.bin'), os.path.join(tmp, 'n.bin')
        with open(verts, 'wb') as out:
            out.write(BgMap(os.path.join(bg, name + '.dat')).raw_vertices)
        r = subprocess.run([hstest, verts, new, "on", edits_p], capture_output=True, text=True)
    m = re.search(r'edits (\d+) applied (\d+) missed (\d+)', r.stdout)
    if r.returncode or not m:
        return True, f'the generator refuses it: {(r.stderr or r.stdout).strip()}'
    if r.stderr.strip():
        return True, r.stderr.strip()
    return False, f'{m[2]} painted tiles applied on {name}' + (f', {m[3]} found no new face' if int(m[3]) else '')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('what', choices=['groups', 'similar', 'check', 'holes'])
    ap.add_argument('--bg', default=DEFAULT_BG)
    ap.add_argument('--edits', default=EDITS)
    ap.add_argument('--same', default=SAME)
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
    files = edit_files(a.edits)
    if a.what == 'holes':
        flagged = {f: e for f, e in files.items() if e['holes'] is not None}
        for f, e in flagged.items():
            names = [n for k in e['keys'] for n in groups.get(k, [])] or ['(no map file has this mesh)']
            print(f, '|', ' '.join(names), '|', e['holes'] or '(no note)')
        print(f'{len(flagged)} meshes marked as having holes or missing pieces')
        return 0
    bad = problems(keys, groups, files, same)
    more, notes = applied(a.bg, keys, groups, files, a.edits)
    bad += more
    notes += unshared(keys, groups, files, same)
    shared = sum(1 for n in groups.values() if len(n) > 1)
    print(f'{len(keys)} map files, {len(groups)} meshes ({shared} shared by variants), '
          f'{len(clashes(keys, groups))} key clashes, {len(same)} maps with several meshes; {len(files)} edits files, '
          f'{sum(1 for e in files.values() if e["done"])} marked done, '
          f'{sum(1 for e in files.values() if e["holes"] is not None)} marked with holes')
    for line in notes:
        print(' ', line)
    for line in bad:
        print('problem:', line)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
