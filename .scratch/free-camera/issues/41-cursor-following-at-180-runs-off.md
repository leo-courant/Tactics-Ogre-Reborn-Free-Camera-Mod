# 41: Cursor following on a turned view runs off the map at 180°

**What to build:** When the cursor walks off the screen on a turned view, the camera follows it on the turned screen, at every Quarter Angle, and never leaves the map.

Found in ticket 37 (2026-12-06), while testing its option 1.

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## What happens

- At 180°, at rest on Denam at Almorica (save 001, Denam's first turn), D-pad right walks the cursor toward the castle, behind its wall. For 8 presses the camera doesn't move; then each press moves it about twice as far as the last, along the game camera's stock right axis (1, 0, -1): target x 21.0, 23.5, 28.8, 40.1, 63.1, 109.3 after presses 11 to 16. The screen then shows only the backdrop.
- Older than ticket 37: the build before it (1aef101) does exactly the same, to the third decimal, and so do both ticket 37 builds (the pivot isn't involved: it stays on the target throughout). Clips: `analysis/harness/t37r-p-180-rest.mp4` (1aef101), `t37o-p-180-rest-clip.mp4` (ticket 37 option 1).
- The same at 180° after a pan (`t37o-p-180-pan-*`). At 90° and 270° the same walk toward the castle is followed correctly (`t37o-p-090-*`, `t37o-p-270-*`).
- It looks like ticket 22's flaw: a move measured on the turned screen (through View build) and made along the game camera's stock right and up, which at 180° point the other way on screen, so each correction pushes further out. Ticket 22 corrected the left stick's pan and the keep-point call (`0x3a3640`), but that call never ran in ticket 37's traces, so the cursor following goes through some other code. Candidates from ticket 37: the keep-cursor-on-screen search `0x398e60` and what places the camera after it.
- A related artefact: with the camera written by `analysis/camfix.py` onto Denam while the cursor was far away, the first press ran off at 180° in every direction (`t37o-m-*`, ticket 37's test notes).

## Acceptance (draft)

- [x] At 90°, 180° and 270°, walking the cursor toward the castle from Denam (16 presses) keeps the camera on the map and the cursor on screen (2026-12-06: the cursor is held at the margin, about 0.6 of the half screen from the middle, every press)
- [x] The same after a 0.3 s pan
- [x] Nothing changes at Yaw Offset 0 (the same targets, press by press, as the build before this ticket)

## Found (2026-12-06, statically)

- The cursor following is in the cursor move itself (`0x35f110`), not in `0x398e60` or the keep-point call. On each cursor step it:
  1. measures how far the new cell is outside the screen's margins (`0x397680`): the cell's point (`0x2dc4a0`) projected with the frame's matrix `0xce1bf0` (`0x28a910`), so on the turned screen; the result is two pixel counts on a 480 × 270 screen, 0 while the cell is inside the margins;
  2. pushes the eye by those along the game camera's stock right (`0x290e90`) and up (`+0x60`), scaled by `0xce4990` / zoom;
  3. hands eye + push to eye from view (`0x290e20`, the call at `0x35f3a4`) and starts a chase toward the result (`0x28b5c0`).
- That is ticket 22's flaw again: measured on the turned screen, moved along the stock axes. Per press, the overshoot left is (I − M) × the overshoot, with M what a stock push does on the turned screen. At 180° M is −1 across the screen, so what is left is twice the overshoot: the doubling seen (x 21.0, 23.5, 28.8, 40.1, 63.1, 109.3). At 90° and 270° (Default View) what is left is 0.71 of it, turned: it converges, slowly and sideways, which is why those walks looked right. In a Bird's-eye View it would be 1.41 at 90° and 270° and 2 at 180°: those diverge too.
- The other callers of the margin measure (`0x3980b0`, `0x398150`, `0x3aa301`, `0x3aaa15`, `0x3aab0e`) only test it for 0 and then centre the camera on a point, which a view turned about the target keeps centred. The other pushes along the stock right (`0x35b075`) move camera slot 1 (story scenes), which isn't turned.

## Built (2026-12-06)

- `mod/src/keep_view.c`: the cursor move's call to eye from view (`0x35f3a4`, found by a pattern from the `lea` of the battle camera at `0x35f379`) is redirected. On a turned view the hook replaces the push with the one that moves the turned screen by the measured shift (`turned_push`, the solve ticket 22 uses about the target), then calls eye from view as the game did. With no turn, or no shift, the call goes through untouched.
  - It solves about the target, not the ground, even right after a pan: from the move's first frame the pivot moves with the target (option 1 of ticket 37, `PIVOT_EASING`). The keep-point hook of ticket 22 now does the same (it was still using the ground solve, which option 1 made wrong; that call has still never been seen running).
  - Log: `keep view: the cursor move's eye-from-view call at RVA 0x35f3a4 … hooked` at start, then `keep view: cursor following at N degrees: push (…) -> (…)` for each corrected push (the first 40).
- Host check (`analysis/ticket41/follow_test.c`, built against `keep_view.c`): overshoot left after one press, stock → corrected. Default View: 90° 0.71 → 0.14, 180° 2.00 → 0.04, 270° 0.71 → 0.14. Bird's-eye View: 90° 1.41 → 0.01, 180° 2.00 → 0.01, 270° 1.41 → 0.01. 0°: 0, untouched. (The 0.14 at 90° and 270° is the damping of the solve; it converges.)

## Tested in the game (2026-12-06, Almorica, Denam's turn, save 001)

Written as each check ran. Session started 14:32 with this ticket's build (logged as `0.1.0-t41`); saves hashed before (`analysis/ticket41/saves-before.sha256`, the same as ticket 37's). Save 001 was highlighted in the load list before the load was confirmed (`t41-list.png`, `t41-confirm.png`). Pictures and clips are in `analysis/harness/`, prefix `t41-`. Method: ticket 37's `analysis/t37/dpadrun.sh` (Reset Camera, Focus Active, turn by keyboard, optionally 0.3 s of left stick, then D-pad presses 0.9 s apart, reading the target and the cell under the middle of the turned view after each).

- **The log:** `keep view: the cursor move's eye-from-view call at RVA 0x35f3a4 (analysis copy: 0x35f3a4) hooked`.
- **180°, at rest, 16 presses right (toward the castle): the camera follows and stays on the map.** Target (19.50, 1.63, 8.50) for 7 presses, then (19.63, 1.32, 8.63), (19.88, 0.70, 8.88), (19.65, 0.70, 9.11), … (17.18, -0.55, 12.60) after 16; the turned middle walks (20, 9) → (13, 8). Before: x 21.0, 23.5, 28.8, 40.1, 63.1, 109.3 after presses 11 to 16, and only the backdrop on screen. Each push past the margin logged, e.g. `cursor following at 180 degrees: push (0.496, 0.000, -0.496) -> (-0.491, 0.000, 0.491)`: the stock push reversed across the screen, and doubled up the screen. End picture `t41-a-180-rest-2end.png` (the cursor is on top of the castle wall, elevation 12, on the right of the screen), clip `t41-a-180-rest.mp4`.
- **90°, at rest, 16 presses up (toward the castle): the camera follows, on the map.** Turned middle (18, 9) → (8, 13); target (17.11, 9.45, 4.51) at the end. Reset Camera after it shows the castle top and the map (`t41-a-090-rest-3reset.png`); the Default View's exact middle is above the castle, where the cursor stands (elevation 11).
- **270°, at rest, 16 presses down: the camera follows, on the map.** Turned middle (20, 7) → (13, 8). Before this ticket (ticket 37's run, `t37o-p-270-rest-2end.png`) the middle drifted sideways to (9, 16), with most of the map off the bottom of the screen; now the map stays in the middle (`t41-a-270-rest-2end.png`).
- **Where the cursor is.** `analysis/ticket41/cursor.py` reads the cursor's cell (the cursor move's object, `+0x1cc0`; the object's address from `tools/memscan/brk.sh` at `0x35f110`) and places its top on the turned screen, as a fraction of the half screen from the middle; `analysis/ticket41/walk.sh` is `dpadrun.sh` with that line added. The three walks above, again (`t41-b-*`): all three walk the cursor from Denam's cell (19, 8) to (3, 8), onto the castle wall (height 11). At the start the cursor is at (0.00, -0.06); the camera starts to follow at press 8, and from then on the cursor stays at x ±0.50 … ±0.61, y ±0.31: **on screen, held at the margin, every press, at 90°, 180° and 270°.** The targets were the same as in the first runs to the second decimal.

- **After a 0.3 s pan (left stick up), the same walks: the camera follows, on the map, and the cursor stays on screen, at 90°, 180° and 270°.**
  - 180° (right): the first press logged `ground: the game moved a turned camera (180 degrees): pivot back to the target, -5.14 along the line of sight, easing to it` (ticket 37's one glide); the cursor then walks (19, 8) → (3, 8) and stays on screen every press, held at x +0.60 from press 10 on (`t41-c-180-pan-1panned.png`, `-2end.png`, clip `t41-c-180-pan.mp4`). Before: the same run-off as at rest, (110.21, -2.59, -78.76) after 16 presses.
  - 90° (up): the pan put the target at (13.90, 1.65, 14.08), the cursor at y -0.68; press 1 brings it back to -0.32, and the walk ends as at rest: target (17.11, 9.46, 4.50), turned middle (8, 13), cursor at (+0.60, +0.30).
  - 270° (down): the pan put the turned middle off the map's edge ("no map"); press 1 brings it back to cell (22, 6), and the walk ends as at rest: target (5.23, 9.36, 16.47), turned middle (13, 8), cursor at (-0.61, -0.32).
  - (The cursor's place right after the pan is worked out about the target, while the view then turns about the ground point, so that one figure is only roughly right.)

- **0° (no turn), the same walk (16 presses left, toward the castle), at rest and after a 0.3 s up-pan:** the hook goes through untouched (no `cursor following at 0` line can be written: it returns before logging). At rest the target goes (19.50, 1.63, 8.50) for 4 presses, then (19.43, 1.80, 8.43), (19.19, 2.40, 8.19), … (14.11, 6.98, 9.53) after 16; after the pan (18.09, 5.08, 7.09), press 1 (18.81, 3.33, 7.81), then the same as at rest from press 9 on, (14.11, 6.98, 9.53) after 16. To compare with the build before this ticket in the next session.

- **Ticket 37's artefact (camera written onto Denam with `analysis/camfix.py` while the cursor is far away), at 180°: fixed.** Cursor on the castle wall (3, 8), outside the turned screen (x +1.01); the first press right brought it to the margin (cell (2, 8), the tower, x +0.61, y +0.31), target (15.48, 2.49, 11.82); two more presses followed it. The cursor (the white diamond on the tower) and the map are on screen at the end (`t41-e-180-far-0start.png`, `-2end.png`). Before: (382.99, 1.80, -355.12) after 6 presses (ticket 37, `t37o-m-*`).
- **State at the end of this session (14:45):** the game was stopped; mod log `analysis/ticket41/mod-after.log`.

### Before: the build of this ticket's start (HEAD 09e17ce, logged as `0.1.0-before-41`)

Restarted 14:46, save 001 highlighted in the load list before the load (`t41-q-list.png`). Same scripts, prefix `t41-q-`.

- **180°, at rest, 16 presses right: the run-off, to the second decimal of ticket 37's.** The cursor's place on the turned screen doubles each press once it reaches the margin: x +0.66, +0.84, +1.21 (off screen), +1.94, +3.41, +6.34, +12.21; target (109.26, -0.27, -79.71) after 16. Clip `t41-q-180-rest.mp4`, end `t41-q-180-rest-2end.png` (backdrop only).
- **180°, after a 0.3 s up-pan: the same,** x +0.84, +1.21, … +12.21, target (110.21, -2.59, -78.76). Clip `t41-q-180-pan.mp4`.
- **270°, at rest:** the cursor drifts to the screen's corner, (-0.92, +0.76) after 16 presses, turned middle (9, 16). With the fix it is held at (-0.61, -0.32), turned middle (13, 8).
- **90°, at rest:** the cursor drifts more slowly, (+0.64, +0.42) after 16. With the fix (+0.61, +0.31).
- **0°, at rest and after the up-pan: every target, press by press, the same as with this ticket's build** (to the two decimals read; `analysis/ticket41/q-000-rest.txt`, `q-000-pan.txt`). **Nothing changes at Yaw Offset 0.**
- **State left (14:53):** game stopped, `dinput8.dll` removed from the game folder (`tor-free-camera.ini` and `.log` are still there), saves unchanged (hashed before and after: `analysis/ticket41/saves-before.sha256`, `saves-after.sha256`). Steam left running. Mod log `analysis/ticket41/mod-before.log`.

## Not tested in the game

- The cursor following in a Bird's-eye View on a turned view (only the host check: before this ticket it diverged there at 90° and 270° too, now it converges). The Bird's-eye View on a turned view starts off the map at 90° and 180° anyway (ticket 37, the older view-step issue), which would make the walk hard to read.
- The keep-point call's change (`0x3a3640`: now solved about the target, as the cursor following): that call has still never been seen running.

## For the user's review

- Preview: https://claude.ai/artifact/Uc1kBRhDKaSjQYuJruUiSK (its files are in `analysis/ticket41/preview/`). The clips to judge: `before-180-rest.mp4` and `after-180-rest.mp4`, then `before-180-pan.mp4` and `after-180-pan.mp4`.
- In the game: a Battle on Denam's turn, B for the free cursor, T twice (180°), then D-pad right 16 times: the cursor walks onto the castle wall, and from the 8th press the camera follows it, keeping it at the right-hand margin. The same with R (90°, D-pad up) or T (270°, D-pad down).
- Pictures that show each acceptance point: `analysis/ticket41/preview/end-180.jpg` and `end-90-270.jpg` (on the map; the per-press cursor places are above), `end-pan-90-270.jpg` with the 180° pan row of `end-180.jpg` (after a pan), `end-0.jpg` with `analysis/ticket41/q-000-*.txt` and the after-build targets above (0°).

## Comments

- 2026-12-06, the user, triage: "41 ready for agent".

- 2026-12-06, the user: "41 is good." Accepted.
