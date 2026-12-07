#!/usr/bin/env python3
"""Hidden Sides editor, local server (ticket 19).

Reads the user's own battle maps from the game folder, runs the mod's Hidden Sides
generator on them (tools/hstest, the same C as the mod) and serves a three.js page
that shows a map with its new faces. Start it with tools/editor/run.sh.

Game data stays on this machine: the server listens on 127.0.0.1 only, and the
decoded meshes and atlases it caches go to analysis/editor/cache/ (gitignored).

  serve.py [--port N] [--bg DIR] [--edits DIR] [--open]   (--open: open the page in the browser)

The user's edits (ticket 19) are the one thing written into the repo: one text
file per map in mod/edits/, coordinates only (tools/editor/README.md). A map that
comes as several meshes (tools/editor/same-maps.txt, ticket 24) has one file naming
each of them. Variants of
a map with the same mesh share that file (tools/editor/meshes.py); it is found by
its mesh line, and a new one is named after the first map file of the mesh.

Endpoints (NAME is a map file name without .dat, e.g. bg003_01_c0_t00):
  GET  /                          the editor page
  GET  /api/maps                  the map files, their mesh, the files sharing it, the map it is
                                  (its meshes), and what its edits file holds (painted tiles,
                                  done, holes), and why it is no Battle's map (notBattle,
                                  null for a Battle map: not-battles.txt, ticket 23), as JSON.
                                  Story rooms are left out (ticket 42): the mod ignores paint there
  GET  /api/map/NAME/thumb.png    a picture of the map in the Default View (tools/hstest/render.c)
  GET  /api/map/NAME/info         header, grid and mesh key, as JSON
  GET  /api/map/NAME/mesh.bin     the map's vertex block (36-byte vertices)
  GET  /api/map/NAME/atlas.png    the map's colour atlas
  GET  /api/map/NAME/edits        the map's edits file, as JSON: its name, text ('' if none),
                                  the meshes it serves (keys, each with its map files), and why
                                  it can't be saved (if so)
  PUT  /api/map/NAME/edits        save them (a file with no edit lines and no done or holes mark is removed)
  POST /api/map/NAME/preview      run the generator with the edits in the body (?mode=on|t16|t13|farlight;
                                  edits apply in "on" only): JSON with the stats, the new vertices
                                  (base64, same layout) and, per new triangle, the tile it shows.
                                  Ticket 34, a floating map's base: turned (base64, a byte per new
                                  triangle, 1 if only a turned view draws it) and hide (the map's
                                  triangles a turned view leaves out), as the mod draws them; the
                                  generator gets the atlas's cut-out mask, as the mod does
"""
import argparse
import base64
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'mapfile'))
from bgmap import BgMap  # noqa: E402

sys.path.insert(0, HERE)
import meshes  # noqa: E402
from meshes import mesh_sum  # noqa: E402

CACHE = os.path.join(ROOT, 'analysis', 'editor', 'cache')
EDITS = os.path.join(ROOT, 'mod', 'edits')
HSTEST = os.path.join(ROOT, 'analysis', 'editor', 'hstest')
RENDER = os.path.join(ROOT, 'analysis', 'editor', 'render')
STEAM_DIRS = ('~/.local/share/Steam', '~/.steam/steam',  # where Steam lives on Linux, native or Flatpak
              '~/.var/app/com.valvesoftware.Steam/.local/share/Steam')
GAME_IN_LIBRARY = os.path.join('steamapps', 'common', 'Tactics Ogre Reborn')
MODES = ('on', 't16', 't13', 'farlight')  # tools/hstest's modes
NAME_RE = re.compile(r'^[A-Za-z0-9_]+$')
STATIC = {'/': ('index.html', 'text/html; charset=utf-8'),
          '/editor.js': ('editor.js', 'text/javascript; charset=utf-8')}

locks = {}  # one per map, so maps decode in parallel
locks_lock = threading.Lock()


def lock_for(name):
    with locks_lock:
        return locks.setdefault(name, threading.Lock())


def atlas_png(m, out):
    """The first btx of the map's texture section: BC7, decoded by Pillow (tools/hstest/atlas.py)."""
    import struct
    from PIL import Image
    b, c = m.b, m.sections['C']
    i = b.find(b'btx', c, c + 0x10000)
    if i < 0:
        raise ValueError('no btx in the texture section')
    w, h = struct.unpack_from('<HH', b, i + 8)
    if b[i + 0x10] != 13:
        raise ValueError(f'atlas format {b[i + 0x10]}, only 13 (BC7) is known')
    Image.frombytes('RGBA', (w, h), b[i + 0x60:i + 0x60 + w * h], 'bcn', 7).save(out)


class Maps:
    def __init__(self, bg):
        self.bg = bg
        self.keys = meshes.survey(bg)  # name -> mesh key and geometry hash
        self.groups = meshes.groups_of(self.keys)  # key -> the map files with that mesh
        self.clashes = meshes.clashes(self.keys, self.groups)
        same = meshes.same_maps()
        self.family = meshes.families(self.keys, same)  # key -> the keys of the same map (ticket 24)
        nb = meshes.not_battles()
        self.hidden = meshes.hidden_maps(self.keys, self.family, nb)  # map -> why it is no Battle's (ticket 23)
        self.story = meshes.story_rooms(self.keys, self.family)  # mesh key -> map files: never listed (ticket 42)
        for line in meshes.problems(self.keys, self.groups, meshes.edit_files(EDITS), same, nb):
            print('warning:', line, flush=True)

    def text(self, fs):
        """The map's edits as one text: its file, or its files merged, main first (meshes.merged)."""
        texts = [open(os.path.join(EDITS, f), encoding='utf-8').read() for f in fs]
        return meshes.merged(texts, self.family) if len(texts) > 1 else texts[0] if texts else ''

    def list(self):
        """Every map file but the story rooms' (ticket 42): the mod draws those as the game does and
        ignores paint there (ticket 40), so there is nothing to paint on them."""
        files = meshes.edit_files(EDITS)
        by_key = meshes.files_by_key(files)
        out, seen = [], {}
        for name, k in sorted(self.keys.items()):
            if k['key'] in self.story:
                continue
            fam = self.family[k['key']]
            fs = meshes.family_files(self.family, by_key, k['key'])
            if len(fs) > 1:  # several files: count what the merged map holds
                if fam[0] not in seen:
                    _, n, done, holes, _ = meshes.read_edits(self.text(fs))
                    seen[fam[0]] = {'edits': n, 'done': done, 'holes': holes}
                e = seen[fam[0]]
            else:
                e = files[fs[0]] if fs else {'edits': 0, 'done': False, 'holes': None}
            out.append({'name': name, 'key': k['key'], 'variants': self.groups[k['key']], 'map': fam[0],
                        'meshes': len(fam), 'file': fs[0] if fs else None,
                        'edits': e['edits'], 'done': e['done'], 'holes': e['holes'],
                        'notBattle': self.hidden.get(fam[0])})
        return out

    def edits(self, name):
        """The map's edits file (found by its first mesh line), and why it can't be saved, if so.
        A map with several meshes has one file for all of them (same-maps.txt). A map with
        several files (painted apart before the list joined them) shows them merged and saves
        into the main one; the others are never changed or removed (others)."""
        key = self.keys[name]['key']
        fam = self.family[key]
        fs = meshes.family_files(self.family, meshes.files_by_key(meshes.edit_files(EDITS)), key)
        refuse = ''
        for k in fam:
            if k in self.clashes:
                refuse = (f'mesh key {k} is shared by different meshes ({" ".join(self.clashes[k])}): '
                          'the mod could not tell them apart, so painting is off (tools/editor/meshes.py)')
        file = fs[0] if fs else self.groups[fam[0]][0] + '.txt'
        return {'file': file, 'exists': bool(fs), 'text': self.text(fs), 'others': fs[1:], 'key': key,
                'variants': self.groups[key],
                'meshes': [{'key': k, 'vertices': int(k.split()[0]), 'sum': k.split()[1], 'variants': self.groups[k]}
                           for k in fam], 'refuse': refuse}

    def save_edits(self, name, text):
        e = self.edits(name)
        if e['refuse']:
            raise ValueError(e['refuse'])
        keys, n, done, holes, bad = meshes.read_edits(text)
        want = [m['key'] for m in e['meshes']]
        if sorted(set(keys)) != sorted(want):
            raise ValueError(f'the text names meshes {", ".join(keys) or "none"}, but {name} is the map '
                             f'with meshes {", ".join(want)}')
        self.preview(name, 'on', text)  # the generator's own parser refuses a malformed file
        if bad:
            raise ValueError(f'line {bad} is not an edit')
        p = os.path.join(EDITS, e['file'])
        if n or done or holes is not None:
            os.makedirs(EDITS, exist_ok=True)
            with open(p + '.tmp', 'w', encoding='utf-8') as f:
                f.write(text)
            os.replace(p + '.tmp', p)
        elif os.path.exists(p):
            os.remove(p)
        return e['file']

    def thumb(self, name):
        """The map in the Default View, without Hidden Sides (Yaw 0 hides them anyway)."""
        self.prepare(name)
        out = self.path(name, '.thumb.png')
        with lock_for(name):
            if not os.path.exists(out):
                from PIL import Image
                with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
                    rgba, ppm = os.path.join(tmp, 'a.rgba'), os.path.join(tmp, 'r.ppm')
                    with open(rgba, 'wb') as f:
                        f.write(Image.open(self.path(name, '.png')).convert('RGBA').tobytes())
                    subprocess.run([RENDER, self.path(name, '.bin'), '-', '0', ppm, rgba], check=True,
                                   capture_output=True)
                    Image.open(ppm).resize((320, 180), Image.LANCZOS).save(out + '.tmp', 'PNG')
                    os.replace(out + '.tmp', out)
        return out

    def path(self, name, ext):
        return os.path.join(CACHE, name + ext)

    def prepare(self, name):
        """Decode the map once; later calls read the cache."""
        src = os.path.join(self.bg, name + '.dat')
        if not os.path.exists(src):
            raise FileNotFoundError(name)
        info_p, mesh_p = self.path(name, '.json'), self.path(name, '.bin')
        with lock_for(name):
            if (not os.path.exists(info_p) or os.path.getmtime(info_p) < os.path.getmtime(src)
                    or not os.path.exists(self.path(name, '.cutout.bin'))):
                m = BgMap(src)
                with open(mesh_p, 'wb') as f:
                    f.write(m.raw_vertices)
                atlas_png(m, self.path(name, '.png'))
                with open(self.path(name, '.cutout.bin'), 'wb') as f:
                    f.write(meshes.cutout_mask(m))
                info = {'name': name, 'mapname': m.mapname, 'width': m.width, 'depth': m.depth,
                        'maxh': m.maxh, 'vertices': len(m.verts),
                        'sum': '%08x' % mesh_sum(m.raw_vertices, len(m.verts))}
                with open(info_p, 'w') as f:
                    json.dump(info, f)
        return json.load(open(info_p))

    def preview(self, name, mode, edits):
        """The generator's new faces with these edits on top, through tools/hstest."""
        self.prepare(name)
        with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
            new_p, shows_p, edits_p, turned_p, hide_p, base_p = (os.path.join(tmp, f) for f in (
                'new.bin', 'shows.txt', 'edits.txt', 'turned.bin', 'hide.txt', 'base.txt'))
            with open(edits_p, 'w') as f:
                f.write(edits if mode == 'on' else '')
            # the mod reads a mesh's cut-out mask where it changes what the generator builds
            # (meshes.py export); elsewhere the mask changes nothing, so giving it always draws the same
            r = subprocess.run([HSTEST, '-c', self.path(name, '.cutout.bin'), '-T', turned_p, '-H', hide_p,
                                '-B', base_p, self.path(name, '.bin'), new_p, mode, edits_p, shows_p],
                               capture_output=True, text=True)
            if r.returncode:
                raise ValueError('hstest: ' + (r.stderr or r.stdout).strip())
            return {'mode': mode, 'stats': r.stdout.split(' ', 1)[1].strip(), 'warning': r.stderr.strip(),
                    'new': base64.b64encode(open(new_p, 'rb').read()).decode(),
                    'shows': open(shows_p).read(),
                    'turned': base64.b64encode(open(turned_p, 'rb').read()).decode(),
                    'hide': [int(x) for x in open(hide_p).read().split()],
                    # ticket 48: a floating map's base, per cell: x z top bot low own cut (steps)
                    'base': [[None if v != v else v for v in map(float, ln.split())]
                             for ln in open(base_p).read().splitlines() if ln.strip()]
                    if os.path.exists(base_p) else []}



def default_bg():
    """The game's Data/bg (ticket 52): the first Steam library on this machine that has the game,
    Steam's own folder first, then the others its libraryfolders.vdf names. The maps are the game's
    data and never in the repo: each artist reads them from their own copy (tools/editor/README.md)."""
    libs = []
    for s in map(os.path.expanduser, STEAM_DIRS):
        libs.append(s)
        try:
            vdf = open(os.path.join(s, 'steamapps', 'libraryfolders.vdf'), encoding='utf-8', errors='replace').read()
        except OSError:
            continue
        libs += [p.replace('\\\\', '\\') for p in re.findall(r'"path"\s+"([^"]+)"', vdf)]
    for lib in libs:
        bg = os.path.join(lib, GAME_IN_LIBRARY, 'Data', 'bg')
        if os.path.isdir(bg):
            return bg
    return os.path.join(os.path.expanduser(STEAM_DIRS[0]), GAME_IN_LIBRARY, 'Data', 'bg')


def check_bg(bg):
    """Stop with a plain message when the game's maps aren't there (a fresh clone has none)."""
    if os.path.isdir(bg) and any(meshes.MAP_RE.match(f) for f in os.listdir(bg)):
        return
    sys.exit(f'No map files of the game in {bg}\n'
             'The editor reads the battle maps (Data/bg/bg*.dat) from your own copy of Tactics Ogre: Reborn.\n'
             'They are the game\'s data, so they are not in the repo. Install the game (Steam), then point\n'
             'the editor at it if it is not found by itself:\n'
             '  make editor GAME="/path/to/Tactics Ogre Reborn"\n'
             '  tools/editor/run.sh --bg "/path/to/Tactics Ogre Reborn/Data/bg"\n'
             'See tools/editor/README.md, "For artists".')


def zig_path():
    """$ZIG, else the Zig docs/mod.md installs, else a zig on the PATH."""
    if os.environ.get('ZIG'):
        return os.environ['ZIG']
    pinned = os.path.expanduser('~/.local/opt/zig-x86_64-linux-0.17.1/zig')
    return pinned if os.access(pinned, os.X_OK) else shutil.which('zig') or pinned


def run_zig(cmd):
    try:
        subprocess.run(cmd, check=True)
    except FileNotFoundError:
        sys.exit(f'Zig not found at {cmd[0]}\n'
                 'The editor builds the mod\'s own generator (tools/hstest) with Zig 0.17.1. Install it as\n'
                 'docs/mod.md says (one folder in ~/.local/opt), or set ZIG=/path/to/zig.')


def build_tools():
    """Compile the generator and the offline renderer natively (no sanitisers, for speed)
    when their sources change."""
    zig = zig_path()
    h = os.path.join(ROOT, 'mod', 'src', 'hidden_sides.h')
    src = os.path.join(ROOT, 'tools', 'hstest', 'render.c')
    if not os.path.exists(RENDER) or os.path.getmtime(RENDER) < max(os.path.getmtime(src), os.path.getmtime(h)):
        print('building', RENDER, flush=True)
        os.makedirs(os.path.dirname(RENDER), exist_ok=True)
        run_zig([zig, 'cc', '-O2', '-std=gnu11', '-o', RENDER, src, '-lm'])
    build_hstest(zig)


def build_hstest(zig):
    srcs = [os.path.join(ROOT, 'tools', 'hstest', 'hstest.c'),
            os.path.join(ROOT, 'mod', 'src', 'hidden_sides.c'),
            os.path.join(ROOT, 'mod', 'src', 'hidden_sides.h')]
    if os.path.exists(HSTEST) and os.path.getmtime(HSTEST) >= max(map(os.path.getmtime, srcs)):
        return
    # baseline x86-64, as the DLL is built: this CPU's FMA would round a few clips differently
    cmd = [zig, 'cc', '-O2', '-mcpu=baseline', '-std=gnu11', '-Wall', '-Wextra', '-Werror', '-o', HSTEST] + srcs[:2] + ['-lm']
    os.makedirs(os.path.dirname(HSTEST), exist_ok=True)
    print('building', HSTEST, flush=True)
    run_zig(cmd)


def handler(maps):
    class H(BaseHTTPRequestHandler):
        def route(self, path):
            parts = path.split('/')
            if len(parts) == 5 and parts[:3] == ['', 'api', 'map'] and NAME_RE.match(parts[3]):
                return parts[3], parts[4]
            return None, None

        def body(self):
            n = int(self.headers.get('Content-Length', 0))
            if n > 4 << 20:
                raise ValueError('too large')
            return self.rfile.read(n).decode('utf-8')

        def do_POST(self):  # noqa: N802
            u = urlparse(self.path)
            name, what = self.route(u.path)
            mode = parse_qs(u.query).get('mode', ['on'])[0]
            if not name or what != 'preview' or mode not in MODES:
                return self.send(404, b'not found', 'text/plain')
            try:
                out = maps.preview(name, mode, self.body())
                return self.send(200, json.dumps(out).encode(), 'application/json')
            except Exception as e:  # noqa: BLE001
                return self.send(400, f'{type(e).__name__}: {e}'.encode(), 'text/plain')

        def do_PUT(self):  # noqa: N802
            name, what = self.route(urlparse(self.path).path)
            if not name or what != 'edits':
                return self.send(404, b'not found', 'text/plain')
            try:
                if name not in maps.keys:
                    return self.send(404, b'not found', 'text/plain')
                return self.send(200, maps.save_edits(name, self.body()).encode(), 'text/plain')
            except Exception as e:  # noqa: BLE001
                return self.send(400, f'{type(e).__name__}: {e}'.encode(), 'text/plain')

        def log_message(self, fmt, *args):
            if not self.path.startswith('/api/map/') or '/info' in self.path or args[1:2] != ('200',):
                sys.stderr.write('%s\n' % (fmt % args))

        def send(self, code, body, ctype):
            self.send_response(code)
            self.send_header('Content-Type', ctype)
            self.send_header('Content-Length', str(len(body)))
            self.send_header('Cache-Control', 'no-store')
            self.end_headers()
            self.wfile.write(body)

        def file(self, path, ctype):
            with open(path, 'rb') as f:
                self.send(200, f.read(), ctype)

        def do_GET(self):  # noqa: N802
            u = urlparse(self.path)
            try:
                if u.path in STATIC:
                    fn, ctype = STATIC[u.path]
                    return self.file(os.path.join(HERE, fn), ctype)
                if u.path == '/api/maps':
                    return self.send(200, json.dumps(maps.list()).encode(), 'application/json')
                name, what = self.route(u.path)
                if name:
                    info = maps.prepare(name)
                    if what == 'info':
                        return self.send(200, json.dumps(info).encode(), 'application/json')
                    if what == 'mesh.bin':
                        return self.file(maps.path(name, '.bin'), 'application/octet-stream')
                    if what == 'atlas.png':
                        return self.file(maps.path(name, '.png'), 'image/png')
                    if what == 'thumb.png':
                        return self.file(maps.thumb(name), 'image/png')
                    if what == 'edits':
                        return self.send(200, json.dumps(maps.edits(name)).encode(), 'application/json')
                return self.send(404, b'not found', 'text/plain')
            except FileNotFoundError as e:
                return self.send(404, str(e).encode(), 'text/plain')
            except Exception as e:  # noqa: BLE001
                return self.send(500, f'{type(e).__name__}: {e}'.encode(), 'text/plain')
    return H


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--port', type=int, default=8765)
    ap.add_argument('--bg', help='the game\'s Data/bg folder (default: found in the Steam libraries)')
    ap.add_argument('--open', action='store_true', help='open the page in the browser')
    ap.add_argument('--edits', help='the folder of edits files (default mod/edits; another one for tests)')
    a = ap.parse_args()
    if a.edits:
        global EDITS
        EDITS = os.path.abspath(a.edits)
    a.bg = os.path.abspath(a.bg or default_bg())
    check_bg(a.bg)
    print('game maps:', a.bg, flush=True)
    print('edits:', EDITS, flush=True)
    os.makedirs(CACHE, exist_ok=True)
    build_tools()
    srv = ThreadingHTTPServer(('127.0.0.1', a.port), handler(Maps(a.bg)))
    url = f'http://127.0.0.1:{a.port}/'
    print(f'Hidden Sides editor: {url}  (Ctrl+C stops it)', flush=True)
    if a.open:
        import webbrowser
        threading.Thread(target=webbrowser.open, args=(url,), daemon=True).start()
    srv.serve_forever()


if __name__ == '__main__':
    main()
