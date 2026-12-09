#!/usr/bin/env python3
"""Offline checks of the settings file code (mod/src/settings.c), ticket 85.

  python3 tools/settingstest/run.py [-v]

Builds tools/settingstest/main.c with the mod's settings.c and log.c into a
Windows exe (Zig, as mod/build.sh), and a second one from BASE_REV's settings.c
to compare the reader against, then runs them under Wine in a prefix of its own
(build/settingstest/pfx), each case in its own folder under build/settingstest/.
Never touches the game folder or the game's prefix. Wine: $WINE, else Proton
Experimental's from the Steam library. -v prints each case's file after the run.

Exits non-zero if a check fails.
"""
import os
import shutil
import subprocess
import sys
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'build', 'settingstest')
ZIG = os.environ.get('ZIG', os.path.expanduser('~/.local/opt/zig-x86_64-linux-0.17.1/zig'))
WINE = os.environ.get('WINE', os.path.expanduser(
    '~/.local/share/Steam/steamapps/common/Proton - Experimental/files/bin/wine'))
HOST = ['flatpak-spawn', '--host'] if os.path.exists('/.flatpak-info') else []
BASE_REV = '66e4f1f'  # the reader before ticket 85
VERBOSE = '-v' in sys.argv

DEFAULTS = open(os.path.join(ROOT, 'mod', 'tor-free-camera.ini'), 'rb').read()
VERSION = open(os.path.join(ROOT, 'mod', 'VERSION')).read().strip()


def git_show(rev, path):
    return subprocess.run(['git', '-C', ROOT, 'show', f'{rev}:{path}'], check=True, capture_output=True).stdout


def build(name, src):
    exe = os.path.join(OUT, name + '.exe')
    subprocess.run([ZIG, 'cc', '-target', 'x86_64-windows-gnu', '-O2', '-std=gnu11', '-Wall', '-Wextra', '-Werror',
                    f'-DMOD_VERSION="{VERSION}"', '-I', src, '-o', exe,
                    os.path.join(ROOT, 'tools', 'settingstest', 'main.c'),
                    os.path.join(src, 'settings.c'), os.path.join(src, 'log.c')], check=True)
    for f in os.listdir(OUT):
        if f.endswith(('.lib', '.pdb')):
            os.remove(os.path.join(OUT, f))
    return exe


def base_sources():
    """BASE_REV's settings.c and log.c, laid out so its #embed finds its ini."""
    d = os.path.join(OUT, 'base')
    os.makedirs(os.path.join(d, 'src'), exist_ok=True)
    for f in ('settings.c', 'settings.h', 'log.c', 'log.h'):
        open(os.path.join(d, 'src', f), 'wb').write(git_show(BASE_REV, 'mod/src/' + f))
    open(os.path.join(d, 'tor-free-camera.ini'), 'wb').write(git_show(BASE_REV, 'mod/tor-free-camera.ini'))
    return os.path.join(d, 'src')


class Case:
    def __init__(self, name, exe, ini=None):
        self.dir = os.path.join(OUT, name)
        shutil.rmtree(self.dir, ignore_errors=True)
        os.makedirs(self.dir)
        self.exe = os.path.join(self.dir, 'settingstest.exe')
        shutil.copy(exe, self.exe)
        self.ini = os.path.join(self.dir, 'tor-free-camera.ini')
        if ini is not None:
            open(self.ini, 'wb').write(ini)

    def popen(self, *args):
        env = ['env', 'WINEPREFIX=' + os.path.join(OUT, 'pfx'), 'WINEDEBUG=-all']
        return subprocess.Popen(HOST + env + [WINE, self.exe, *args], stdout=subprocess.PIPE,
                                stderr=subprocess.DEVNULL, text=True)

    def run(self, *args):
        out = self.popen(*args).communicate(timeout=120)[0]
        return out.strip().splitlines()[-1] if out.strip() else ''

    def file(self):
        return open(self.ini, 'rb').read() if os.path.exists(self.ini) else None

    def log(self):
        """The log's settings lines, without their times."""
        lines = open(os.path.join(self.dir, 'tor-free-camera.log'), 'rb').read().decode().splitlines()
        return [l[13:] for l in lines if l[13:].startswith('settings:')]

    def stat(self):
        st = os.stat(self.ini)
        return (st.st_ino, st.st_mtime_ns, st.st_size)

    def leftovers(self):
        return sorted(f for f in os.listdir(self.dir) if f not in (
            'settingstest.exe', 'tor-free-camera.ini', 'tor-free-camera.log'))


failures = []


def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + (f'\n      {detail}' if detail and not ok else ''))
    if not ok:
        failures.append(what)


def names(text):
    """(section, name) of each entry, in order."""
    out, sec = [], ''
    for l in text.decode('utf-8-sig').splitlines():
        l = l.split(';')[0].split('#')[0].strip()
        if l.startswith('['):
            sec = l[1:l.index(']')].strip().lower()
        elif '=' in l:
            out.append((sec, l.split('=')[0].strip().lower()))
    return out


def crlf(text):
    return text.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')


def appended(old, new_exe, base_exe, name, expect_added, expect_tail=None):
    """An older file: gains exactly expect_added at its end, the player's bytes kept,
    the settings read as the old reader reads the old file, and a second start leaves it be."""
    c = Case(name, new_exe, old)
    ino = os.stat(c.ini).st_ino
    s1 = c.run()
    after = c.file()
    if VERBOSE:
        print(f'--- {name} after:\n' + after.decode('utf-8-sig'))
    check(f'{name}: the player\'s bytes are kept, byte for byte, in front', after.startswith(old))
    tail = after[len(old):]
    added = [n for n in names(after) if n not in names(old)]
    check(f'{name}: exactly the missing entries are added', added == expect_added, f'{added}')
    check(f'{name}: every added entry and comment line is from the defaults',
          all(l in DEFAULTS.replace(b'\r\n', b'\n').split(b'\n') or l.startswith((b'; added by ', b'['))
              or l == b'' for l in tail.replace(b'\r\n', b'\n').split(b'\n')))
    if expect_tail is not None:
        check(f'{name}: the end is as expected', tail == expect_tail, repr(tail))
    check(f'{name}: written beside it and renamed over it (a new file), nothing left behind',
          c.leftovers() == [] and os.stat(c.ini).st_ino != ino)
    log = c.log()
    check(f'{name}: the log names what was added',
          any(l.startswith('settings: tor-free-camera.ini lacked') for l in log), f'{log}')
    b = Case(name + '-base', base_exe, old)
    s0 = b.run()
    check(f'{name}: the settings in effect are the same as the old reader gives the old file', s0 == s1,
          f'\n      base {s0}\n      new  {s1}')
    st = c.stat()
    s2 = c.run()
    check(f'{name}: a second start leaves the now complete file alone (same inode, time, size)',
          c.stat() == st and c.file() == after and s2 == s1)
    return c


def main():
    os.makedirs(OUT, exist_ok=True)
    new_exe = build('new', os.path.join(ROOT, 'mod', 'src'))
    base_exe = build('base', base_sources())

    # 1. A fresh install: no file, the defaults written, byte-identical.
    c = Case('fresh', new_exe)
    s = c.run()
    check('fresh: the defaults are written byte-identical to mod/tor-free-camera.ini', c.file() == DEFAULTS)
    st = c.stat()
    check('fresh: and read with no problem', any('read tor-free-camera.ini (0 problems)' in l for l in c.log()))
    c.run()
    check('fresh: a second start leaves the complete file alone', c.stat() == st and c.leftovers() == [])
    defaults_settings = s

    # 2. The 0.1.0 release's file (ticket 11), as it shipped (CRLF): the one the
    #    game folder held until 2026-12-08. No flick, no tilt; settle_degrees and
    #    invert_stick_zoom.
    v010 = git_show('9cc7602', 'mod/tor-free-camera.ini')
    expect = crlf(b'\n; added by ' + VERSION.encode() + b'''
[camera]
; Tilting speed (the camera raised from 30 up to 45 degrees): with the stick,
; in degrees a second at full tilt; with the mouse, in degrees per pixel moved.
stick_tilt_speed = 30
mouse_tilt_speed = 0.1
; A quick flick of the stick (let go within 0.2 s) turns a quarter turn, on to
; the next of 0, 90, 180 and 270 degrees. false: every push turns freely.
flick_quarter_turn = true
; true reverses the direction. Stick or mouse up raises the camera; the zoom is
; on the D-pad up/down in Camera Mode, and on the mouse wheel.
invert_stick_tilt = false
invert_mouse_tilt = false
''')
    c = appended(v010, new_exe, base_exe, 'v0.1.0', [
        ('camera', 'stick_tilt_speed'), ('camera', 'mouse_tilt_speed'), ('camera', 'flick_quarter_turn'),
        ('camera', 'invert_stick_tilt'), ('camera', 'invert_mouse_tilt')], expect)
    check('v0.1.0: read with no problem (settle_degrees skipped, invert_stick_zoom read)',
          any('read tor-free-camera.ini (0 problems)' in l for l in c.log()), f'{c.log()}')
    check('v0.1.0: the settings are the defaults', c.run() == defaults_settings)

    # 3. The same file edited by a player, saved with LF endings and no final newline:
    #    their values stay in effect, invert_stick_zoom = true counts as invert_dpad_zoom.
    edited = (v010.replace(b'\r\n', b'\n').replace(b'stick_turn_speed = 120', b'stick_turn_speed = 200')
              .replace(b'invert_stick_zoom = false', b'invert_stick_zoom = true')
              .replace(b'camera_mode = Tab', b'camera_mode = Space').rstrip(b'\n'))
    c = appended(edited, new_exe, base_exe, 'edited-lf', [
        ('camera', 'stick_tilt_speed'), ('camera', 'mouse_tilt_speed'), ('camera', 'flick_quarter_turn'),
        ('camera', 'invert_stick_tilt'), ('camera', 'invert_mouse_tilt')])
    check('edited-lf: the new lines take the file\'s LF endings', b'\r' not in c.file())
    check('edited-lf: the last line is ended, then a blank line before the added part',
          c.file()[len(edited):].startswith(b'\n\n; added by '))
    s = c.run()
    check('edited-lf: the player\'s values are in effect',
          'stick_turn_speed=200 ' in s and 'invert_dpad_zoom=1 ' in s and 'key_camera_mode=0x20 ' in s, s)

    # 4. A file written between tickets 38 and 64: no speeds, no flick, no invert_mouse_turn.
    v38 = git_show('fa8a200', 'mod/tor-free-camera.ini')
    appended(v38, new_exe, base_exe, 'ticket-38', [
        ('camera', 'stick_turn_speed'), ('camera', 'mouse_turn_speed'), ('camera', 'stick_tilt_speed'),
        ('camera', 'mouse_tilt_speed'), ('camera', 'flick_quarter_turn'), ('camera', 'invert_mouse_turn'),
        ('camera', 'invert_stick_tilt'), ('camera', 'invert_mouse_tilt')])

    # 5. A file that ends in the right section: no second header. Here [camera] last,
    #    missing one camera entry and one keyboard entry.
    text = DEFAULTS.replace(b'\r\n', b'\n')
    cam = text[text.index(b'[camera]'):text.index(b'[controller]')]
    rest = text[text.index(b'[controller]'):]
    reordered = crlf(rest + b'\n' + cam.replace(b'stick_tilt_speed = 30\n', b'').rstrip(b'\n') + b'\n')
    reordered = reordered.replace(b'reset_camera = F\r\n', b'')
    c = appended(reordered, new_exe, base_exe, 'ends-in-camera', [('camera', 'stick_tilt_speed'),
                                                                  ('keyboard', 'reset_camera')])
    tail = c.file()[len(reordered):].replace(b'\r\n', b'\n')
    check('ends-in-camera: no [camera] header added (the file already ends in it); [keyboard] added',
          b'[camera]' not in tail and tail.count(b'[keyboard]') == 1, repr(tail))

    # 6. A UTF-8 byte order mark (Notepad) stays.
    bom = b'\xef\xbb\xbf' + v010
    c = appended(bom, new_exe, base_exe, 'bom', [
        ('camera', 'stick_tilt_speed'), ('camera', 'mouse_tilt_speed'), ('camera', 'flick_quarter_turn'),
        ('camera', 'invert_stick_tilt'), ('camera', 'invert_mouse_tilt')])

    # 7. The reader is unchanged: a complete file with bad lines logs the same
    #    problems as before and isn't written to.
    bad = DEFAULTS.replace(b'stick_turn_speed = 120', b'stick_turn_speed = fast\r\n[oops\r\nnonsense\r\n'
                           b'bogus = 1\r\nstick_turn_speed = 120')
    c = Case('bad-lines', new_exe, bad)
    b = Case('bad-lines-base', base_exe, bad)
    st = c.stat()
    s1, s0 = c.run(), b.run()
    check('bad-lines: same settings and same log lines as the old reader', s1 == s0 and c.log() == b.log(),
          f'\n      base {b.log()}\n      new  {c.log()}')
    check('bad-lines: a complete file with bad lines is not written to', c.stat() == st and c.leftovers() == [])

    # 8. The reload watcher doesn't loop after an append: one read in 4 s.
    c = Case('watch-after-append', new_exe, v010)
    c.run('watch', '4')
    reads = [l for l in c.log() if l.startswith('settings: read ')]
    check('watch-after-append: read once in 4 s of polling after the append', len(reads) == 1, f'{c.log()}')

    # 9. Control: the watcher in this harness does see a change, and a reload never appends
    #    (only a start does): swap in the old file while it polls.
    c = Case('watch-control', new_exe, DEFAULTS)
    p = c.popen('watch', '5')
    time.sleep(2.5)
    open(c.ini, 'wb').write(v010)
    p.communicate(timeout=120)
    reads = [l for l in c.log() if l.startswith('settings: read ')]
    check('watch-control: the change is read (2 reads), and the reload adds nothing',
          len(reads) == 2 and c.file() == v010, f'{c.log()}')

    # 10. Can't write (read-only folder): the file is left as it was, the log says so.
    c = Case('read-only-folder', new_exe, v010)
    os.chmod(c.dir, 0o555)
    try:
        s = c.popen().communicate(timeout=120)[0]
    finally:
        os.chmod(c.dir, 0o755)
    check('read-only-folder: the file is left as it was, nothing left behind',
          c.file() == v010 and c.leftovers() == [])

    # 11. A read-only file: Wine's rename refuses or not; either way, nothing half done.
    c = Case('read-only-file', new_exe, v010)
    os.chmod(c.ini, 0o444)
    c.run()
    os.chmod(c.ini, 0o644)
    after = c.file()
    print(f'info  read-only-file: {"left as it was" if after == v010 else "appended"}; log: '
          + next((l for l in c.log() if 'lacked' in l or "couldn't" in l), '?'))
    check('read-only-file: the old file or the whole new one, nothing left behind',
          (after == v010 or after.startswith(v010) and after.endswith(b'invert_mouse_tilt = false\r\n'))
          and c.leftovers() == [])

    print(f'\n{len(failures)} failed' if failures else '\nall passed')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
