# 85: A player's settings survive an update

**What to build:** [ADR 0011](../../../docs/adr/0011-the-players-settings-file-is-never-overwritten.md).
1. Take `tor-free-camera.ini` out of the release zip (`tools/package.sh`). The mod already writes it when it's missing.
2. On start, if the existing file lacks entries that this version knows, append them with their comments at the end, under `; added by <version>`, in the same section layout as the shipped defaults. Never change, reorder or remove a line the player has.

Decided by the user, 2026-12-08 (release grilling, Q6 and Q7).

**Blocked by:** none

**Status:** ready-for-human (2026-12-08): awaiting the user's review

## Notes

- Appended entries need their section header: if the file's last section isn't the right one, append a new `[camera]` (etc.) header before them. The reader must accept a section that appears twice. Check `mod/src/settings.c`.
- Old names that are still read (`invert_stick_zoom`, read as `invert_dpad_zoom`) count as present: don't append the new name beside them.
- `settle_degrees`, skipped without a word, stays skipped.
- Write the file safely (write a temp file, then rename), so a crash never leaves a half file, and only when something is missing.
- The mod reloads the file within a second of a change. The append must not set off an endless reload loop.

## Acceptance

- [x] The zip has no ini. A fresh install writes the defaults as before (byte-identical to `mod/tor-free-camera.ini`).
- [x] A file from before ticket 65 (no tilt entries) gains exactly the missing entries at the end; the player's lines are byte-identical before and after.
- [x] A complete file is never written to.
- [x] `docs/mod.md`'s settings section and `mod/dist/README.txt` say both.

## Done (2026-12-08)

**What changed**

- `tools/package.sh`: the zip no longer holds `tor-free-camera.ini` (three lines; a comment says why).
- `mod/src/settings.c`: on start, an existing file goes through `add_missing` before it's read. The entries of the default file (`mod/tor-free-camera.ini`, already embedded in the DLL) are compared with the player's, section by section, names not case-sensitive. If none is missing, the file isn't opened for writing. Otherwise the new file is the player's bytes exactly as they were, then a blank line, `; added by <version>`, and each missing entry with the comment lines above it in the defaults (once per comment group), under its section's header. The header is left out when the file already ends in that section. The new lines use the file's line endings (CRLF unless the file is LF only); a last line with no newline gets one. The result is written to `tor-free-camera.ini.new`, flushed, and renamed over the file (`MoveFileExW`, replace existing, write-through). If anything fails, the `.new` file is deleted, the file is left as it was, and the log says so. The log names what was added. `invert_stick_zoom` counts as `invert_dpad_zoom` (one `current_name` that the reader uses too). `settle_degrees` isn't in the defaults, so it's never added. The reader's line splitting moved into `split_line`/`take_line`, shared with the new code. Its behaviour is unchanged (checked against the old reader, below).
- Only the start appends; the reload (`settings_poll`) only reads. The watcher's stamp is taken after the append, so the append can't start a reload, let alone a loop.
- `docs/mod.md` (Settings file) and `mod/dist/README.txt` (INSTALL step 2 and 3, SETTINGS): the zip has no ini, an update keeps the player's file, new settings are added at its end.
- New: `tools/settingstest/` (`main.c`, `run.py`), offline checks. It builds a small Windows exe around the real `settings.c` and `log.c`, and a second one from `66e4f1f`'s `settings.c` to compare the reader with. It runs them under Proton Experimental's Wine in a prefix of its own (`build/settingstest/pfx`). No game, no game folder, no game prefix: `python3 tools/settingstest/run.py [-v]`.

**Before and after: the 0.1.0 release's file**

The game folder's file is the 0.1.0 release's `tor-free-camera.ini` (`git show 9cc7602:mod/tor-free-camera.ini`). The 11 copies earlier tickets saved of it (`analysis/ticket44/game-ini-before.ini` ... `analysis/ticket82/found/tor-free-camera.ini`, main tree) are all byte-identical to that commit's file, so the test runs on the real file. Before, its `[camera]` section and its end:

```
[camera]
; Free Turn speed with a stick, in degrees a second at full tilt.
stick_turn_speed = 120
; Free Turn speed with the mouse, in degrees per pixel moved.
mouse_turn_speed = 0.25
; Settling: a Free Turn let go within this many degrees of a quarter turn
; (0, 90, 180, 270) settles onto it. 0 turns settling off; at most 45.
settle_degrees = 10
; true reverses the direction.
invert_stick_turn = false
invert_mouse_turn = false
invert_stick_zoom = false
invert_wheel_zoom = false
...
; Reset Camera, at any time.
reset_camera = F
```

After one start, the same bytes, then (CRLF, as the file's):

```
; Reset Camera, at any time.
reset_camera = F

; added by 0.1.0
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
```

(`0.1.0` is `mod/VERSION` today; ticket 88's 0.9.0 makes it `; added by 0.9.0`.) `invert_dpad_zoom` isn't added: `invert_stick_zoom` stands for it. `settle_degrees` stays where it is and is still skipped without a word. Log: `settings: tor-free-camera.ini lacked 5 entries this version knows; added at its end: stick_tilt_speed, mouse_tilt_speed, flick_quarter_turn, invert_stick_tilt, invert_mouse_tilt`, then `read tor-free-camera.ini (0 problems)` with the defaults.

**How it was checked** (`tools/settingstest/run.py`, all passed)

- **Fresh install:** no file. The mod writes one byte-identical to `mod/tor-free-camera.ini` and reads it with 0 problems. A second start leaves it alone (same inode, time, size; no `.new`).
- **The 0.1.0 file** (above): the old bytes are the new file's start, byte for byte. The added part is exactly the expected text. Every added line is a line of the defaults (or the `; added by` line or a header). The settings in effect are the same as the old reader gives the old file (the defaults). The file is a new inode (written beside, renamed over), with nothing left behind. A second start leaves it alone.
- **The same file edited by a player, LF endings, no final newline** (`stick_turn_speed = 200`, `invert_stick_zoom = true`, keyboard `camera_mode = Space`): kept byte for byte. The last line gets its `\n`, then a blank line. The added lines are LF too. The player's values stay in effect (`invert_dpad_zoom` 1 from the old name; not appended).
- **A file from between tickets 38 and 64** (`fa8a200`): gains the 8 missing entries (speeds, tilt, flick, `invert_mouse_turn`) under one `[camera]`.
- **A file that already ends in `[camera]`**, missing one camera entry and one keyboard entry: no second `[camera]`; a `[keyboard]` header before the keyboard entry.
- **A UTF-8 byte order mark** (Notepad): kept.
- **The reader is unchanged:** a complete file with bad lines (bad value, `[oops`, `nonsense`, `bogus = 1`) gives the same settings and the same log lines as `66e4f1f`'s reader. It isn't written to.
- **No reload loop:** after the append, 4 s of `settings_poll` every 0.1 s (as the frame loop) give one read, the start's. Control: with a complete file, the 0.1.0 file swapped in while it polls is read (2 reads) and not appended to (only a start appends).
- **Can't write:** in a read-only folder, the file is left as it was and nothing is left behind. A read-only file: Wine's rename refuses (error 5); the file is left as it was, `.new` deleted, and the log says `couldn't add the 5 new entries ... it's left as it was, and they keep their defaults`.
- **Zip:** `tools/package.sh` run in a copy of the repo with stubbed DLL build and edits export (the real one reads the game's map files; not run): the zip lists `dinput8.dll`, `README.txt`, `LICENSE.txt`, `tor-free-camera-edits/`, and no ini. `mod/build.sh` builds clean (`-Werror`).

**Not checked / known edges**

- Not run in the game (as asked: the game folder wasn't touched). The code that runs in the DLL is the same `settings.c`, built the same way; what the harness can't show is native Windows (only Wine) and the DLL's own start-up order. In the DLL, `settings_load` runs once from `dllmain.c` after `log_open`, the same as in the harness. The first real run will happen when the user installs the beta over their own folder: the log line above should appear once, and the file should end as shown.
- An entry the player commented out (`; stick_tilt_speed = 30`) counts as missing and is appended once, active, with the default value. That's the value the commented-out line already left in effect.
- A file of 16 KB or more isn't appended to (the log says so); the reader only reads its first 16 KB anyway.
- Renaming over the file replaces it with a new one: file attributes the player set on it (hidden, say) are not carried over. A read-only file is refused, as above, and kept.
