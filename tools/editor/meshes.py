#!/usr/bin/env python3
"""Which battle map files share a mesh, and which edits file each mesh has (ticket 19, slice 4).

The mod tells meshes apart by their key: vertex count and hs_mesh_sum, an FNV-1a hash
of 64 sampled positions (mod/src/hidden_sides.c). Variants of a map (_t00, _t20, ...)
often keep the mesh and change only the atlas (colours, season) or a few UVs. They
share one edits file, because an edit names tiles by where they sit, never by
texture: each variant then shows its own version of the painted tiles.

The key is only safe if no two meshes with different geometry share it. The survey
checks that by hashing every position and normal of each file (the geometry); two
files under one key with different geometry are a clash, and the key would have to
be widened in hs_mesh_sum, the hook and the editor together.

  meshes.py groups   one line per mesh shared by more than one file
  meshes.py check    exit 1 if a key clashes, an edits file is malformed, names no
                     known mesh, or two edits files name one mesh (the mod would take
                     whichever it finds first). Each file that names a known mesh is
                     also applied by the generator itself (tools/hstest, the mod's own
                     parser and code) to the first map file of that mesh; painted tiles
                     that find no new face are reported, but don't fail the check.
                     tools/package.sh runs it before a release.

Options: --bg DIR (the game's Data/bg), --edits DIR (default mod/edits).
The survey decodes every map once and caches the keys in analysis/editor/cache/keys.json.
"""
import argparse
import hashlib
import json
import os
import re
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


def clashes(keys, groups):
    """Keys shared by files whose geometry differs: the mod could not tell those meshes apart."""
    return {k: names for k, names in groups.items() if len({keys[n]['geometry'] for n in names}) > 1}


def read_edits(text):
    """(key or None, edit lines, done, first bad line or 0), as hs_parse_edits reads the file."""
    key, n, done, bad = None, 0, False, 0
    for i, line in enumerate(text.splitlines(), 1):
        t = ' '.join(line.split('#')[0].split())
        if not t:
            continue
        if t.startswith('mesh '):
            p = t.split()
            if len(p) == 3 and p[1].isdigit() and re.fullmatch(r'[0-9a-fA-F]{1,8}', p[2]):
                key = '%d %08x' % (int(p[1]), int(p[2], 16))
            else:
                bad = bad or i
        elif t == 'done':
            done = True
        elif EDIT_RE.match(t):
            n += 1
        else:
            bad = bad or i
    return key, n, done, bad


def edit_files(edits_dir=EDITS):
    """{file name: {'key', 'edits', 'done', 'bad'}} for every edits file."""
    out = {}
    if os.path.isdir(edits_dir):
        for f in sorted(os.listdir(edits_dir)):
            if f.endswith('.txt'):
                key, n, done, bad = read_edits(open(os.path.join(edits_dir, f), encoding='utf-8').read())
                out[f] = {'key': key, 'edits': n, 'done': done, 'bad': bad}
    return out


def files_by_key(files):
    """{key: [file names]} (a file with no mesh line is under None)"""
    out = {}
    for f, e in files.items():
        out.setdefault(e['key'], []).append(f)
    return out


def problems(keys, groups, files):
    """Everything `check` refuses, one line each."""
    out = []
    for k, names in clashes(keys, groups).items():
        out.append(f'key {k} is shared by different meshes: {" ".join(names)}')
    for f, e in files.items():
        if e['bad']:
            out.append(f'{f} line {e["bad"]} is not an edit')
        if not e['key']:
            out.append(f'{f} has no mesh line: the mod never applies it')
        elif e['key'] not in groups:
            out.append(f'{f} names mesh {e["key"]}, which no map file has')
    for k, fs in files_by_key(files).items():
        if k and len(fs) > 1:
            out.append(f'mesh {k} has {len(fs)} edits files ({" ".join(fs)}): the mod takes whichever it finds first')
    return out


def applied(bg, keys, groups, files, edits_dir):
    """Runs each edits file through the generator (tools/hstest) on its mesh: (problems, notes)."""
    sys.path.insert(0, HERE)
    from serve import HSTEST, build_hstest, zig_path  # noqa: E402 (the editor builds hstest the same way)
    build_hstest(zig_path())
    bad, notes = [], []
    for f, e in files.items():
        if e['bad'] or e['key'] not in groups:
            continue  # already reported
        name = groups[e['key']][0]
        with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
            verts, new = os.path.join(tmp, 'v.bin'), os.path.join(tmp, 'n.bin')
            with open(verts, 'wb') as out:
                out.write(BgMap(os.path.join(bg, name + '.dat')).raw_vertices)
            r = subprocess.run([HSTEST, verts, new, 'on', os.path.join(edits_dir, f)], capture_output=True, text=True)
        m = re.search(r'edits (\d+) applied (\d+) missed (\d+)', r.stdout)
        if r.returncode or not m:
            bad.append(f'{f}: the generator refuses it: {(r.stderr or r.stdout).strip()}')
        elif r.stderr.strip():
            bad.append(f'{f}: {r.stderr.strip()}')
        else:
            notes.append(f'{f}: {m[2]} painted tiles applied on {name}' +
                         (f', {m[3]} found no new face' if int(m[3]) else ''))
    return bad, notes


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('what', choices=['groups', 'check'])
    ap.add_argument('--bg', default=DEFAULT_BG)
    ap.add_argument('--edits', default=EDITS)
    a = ap.parse_args()
    keys = survey(a.bg)
    groups = groups_of(keys)
    if a.what == 'groups':
        for k, names in groups.items():
            if len(names) > 1:
                print(k, ' '.join(names))
        return 0
    files = edit_files(a.edits)
    bad = problems(keys, groups, files)
    more, notes = applied(a.bg, keys, groups, files, a.edits)
    bad += more
    shared = sum(1 for n in groups.values() if len(n) > 1)
    print(f'{len(keys)} map files, {len(groups)} meshes ({shared} shared by variants), '
          f'{len(clashes(keys, groups))} key clashes; {len(files)} edits files, '
          f'{sum(1 for e in files.values() if e["done"])} marked done')
    for line in notes:
        print(' ', line)
    for line in bad:
        print('problem:', line)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
