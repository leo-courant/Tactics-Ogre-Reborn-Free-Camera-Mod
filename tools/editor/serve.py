#!/usr/bin/env python3
"""Hidden Sides editor, local server (ticket 19).

Reads the user's own battle maps from the game folder, runs the mod's Hidden Sides
generator on them (tools/hstest, the same C as the mod) and serves a three.js page
that shows a map with its new faces. Start it with tools/editor/run.sh.

Game data stays on this machine: the server listens on 127.0.0.1 only, and the
decoded meshes and atlases it caches go to analysis/editor/cache/ (gitignored).

  serve.py [--port N] [--bg DIR]

Endpoints (NAME is a map file name without .dat, e.g. bg003_01_c0_t00):
  /                          the editor page
  /api/maps                  the map files, as JSON
  /api/map/NAME/info         header, grid, generator stats, as JSON
  /api/map/NAME/mesh.bin     the map's vertex block (36-byte vertices)
  /api/map/NAME/new.bin      the generator's new vertices, same layout (?mode=on|t16|t13|farlight)
  /api/map/NAME/atlas.png    the map's colour atlas
"""
import argparse
import json
import os
import re
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'mapfile'))
from bgmap import BgMap  # noqa: E402

CACHE = os.path.join(ROOT, 'analysis', 'editor', 'cache')
HSTEST = os.path.join(ROOT, 'analysis', 'editor', 'hstest')
DEFAULT_BG = os.path.expanduser('~/.local/share/Steam/steamapps/common/Tactics Ogre Reborn/Data/bg')
MODES = ('on', 't16', 't13', 'farlight')
NAME_RE = re.compile(r'^[A-Za-z0-9_]+$')
MAP_RE = re.compile(r'^bg\d{3}_[0-9A-F]{2}_.*\.dat$')  # battle maps (not bg_common.dat)
STATIC = {'/': ('index.html', 'text/html; charset=utf-8'),
          '/editor.js': ('editor.js', 'text/javascript; charset=utf-8')}

lock = threading.Lock()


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

    def list(self):
        return sorted(f[:-4] for f in os.listdir(self.bg) if MAP_RE.match(f))

    def path(self, name, ext):
        return os.path.join(CACHE, name + ext)

    def prepare(self, name, mode='on'):
        """Decode the map and run the generator once; later calls read the cache."""
        src = os.path.join(self.bg, name + '.dat')
        if not os.path.exists(src):
            raise FileNotFoundError(name)
        info_p, mesh_p = self.path(name, '.json'), self.path(name, '.bin')
        new_p, stats_p = self.path(name, f'.{mode}.new.bin'), self.path(name, f'.{mode}.stats')
        with lock:
            fresh = os.path.exists(info_p) and os.path.getmtime(info_p) >= os.path.getmtime(HSTEST)
            if not fresh:
                m = BgMap(src)
                with open(mesh_p, 'wb') as f:
                    f.write(m.raw_vertices)
                atlas_png(m, self.path(name, '.png'))
                info = {'name': name, 'mapname': m.mapname, 'width': m.width, 'depth': m.depth,
                        'maxh': m.maxh, 'vertices': len(m.verts)}
                with open(info_p, 'w') as f:
                    json.dump(info, f)
                for md in MODES:  # stale generator output
                    for ext in ('.new.bin', '.stats'):
                        p = self.path(name, f'.{md}{ext}')
                        if os.path.exists(p):
                            os.remove(p)
            if not os.path.exists(new_p):
                r = subprocess.run([HSTEST, mesh_p, new_p, mode], capture_output=True, text=True)
                if r.returncode:
                    raise RuntimeError('hstest: ' + r.stderr)
                with open(stats_p, 'w') as f:
                    f.write(r.stdout.split(' ', 1)[1].strip())
        info = json.load(open(info_p))
        info['mode'] = mode
        info['stats'] = open(stats_p).read()
        return info


def build_hstest():
    """Compile the generator natively (no sanitisers, for speed) when its sources change."""
    srcs = [os.path.join(ROOT, 'tools', 'hstest', 'hstest.c'),
            os.path.join(ROOT, 'mod', 'src', 'hidden_sides.c'),
            os.path.join(ROOT, 'mod', 'src', 'hidden_sides.h')]
    if os.path.exists(HSTEST) and os.path.getmtime(HSTEST) >= max(map(os.path.getmtime, srcs)):
        return
    zig = os.environ.get('ZIG', os.path.expanduser('~/.local/opt/zig-x86_64-linux-0.17.1/zig'))
    cmd = [zig, 'cc', '-O2', '-std=gnu11', '-Wall', '-Wextra', '-Werror', '-o', HSTEST] + srcs[:2] + ['-lm']
    print('building', HSTEST, flush=True)
    subprocess.run(cmd, check=True)


def handler(maps):
    class H(BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):
            if not self.path.startswith('/api/map/') or '/info' in self.path:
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
            q = parse_qs(u.query)
            try:
                if u.path in STATIC:
                    fn, ctype = STATIC[u.path]
                    return self.file(os.path.join(HERE, fn), ctype)
                if u.path == '/api/maps':
                    return self.send(200, json.dumps(maps.list()).encode(), 'application/json')
                parts = u.path.split('/')
                if len(parts) == 5 and parts[:3] == ['', 'api', 'map'] and NAME_RE.match(parts[3]):
                    name, what = parts[3], parts[4]
                    mode = q.get('mode', ['on'])[0]
                    if mode not in MODES:
                        return self.send(400, b'bad mode', 'text/plain')
                    info = maps.prepare(name, mode)
                    if what == 'info':
                        return self.send(200, json.dumps(info).encode(), 'application/json')
                    if what == 'mesh.bin':
                        return self.file(maps.path(name, '.bin'), 'application/octet-stream')
                    if what == 'new.bin':
                        return self.file(maps.path(name, f'.{mode}.new.bin'), 'application/octet-stream')
                    if what == 'atlas.png':
                        return self.file(maps.path(name, '.png'), 'image/png')
                return self.send(404, b'not found', 'text/plain')
            except FileNotFoundError as e:
                return self.send(404, str(e).encode(), 'text/plain')
            except Exception as e:  # noqa: BLE001
                return self.send(500, f'{type(e).__name__}: {e}'.encode(), 'text/plain')
    return H


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--port', type=int, default=8765)
    ap.add_argument('--bg', default=DEFAULT_BG, help='the game\'s Data/bg folder')
    a = ap.parse_args()
    os.makedirs(CACHE, exist_ok=True)
    build_hstest()
    srv = ThreadingHTTPServer(('127.0.0.1', a.port), handler(Maps(a.bg)))
    print(f'Hidden Sides editor: http://127.0.0.1:{a.port}/', flush=True)
    srv.serve_forever()


if __name__ == '__main__':
    main()
