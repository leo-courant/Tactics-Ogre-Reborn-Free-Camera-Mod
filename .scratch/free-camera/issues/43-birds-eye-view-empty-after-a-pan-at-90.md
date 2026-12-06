# 43: The Bird's-eye View shows only the backdrop after a pan to the map's edge at 90°

**What to build:** A view step into a Bird's-eye View from a turned, panned view lands over the map.

Found by the agent on ticket 18 (2026-12-06), in passing; not caused by that ticket.

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## What happens

- Almorica, save 001, Denam's turn, view turned to 90°. After panning with the left stick to the map's edge by the gate, the step into the Bird's-eye View showed only the backdrop: `analysis/harness/t18c-bird.png`.
- The mod's log at that moment has `ground: the game moved a turned camera ... pivot back to the target` (ticket 37's option 1 letting go of the ground point): `analysis/ticket18/run1-mod.log`.
- Without a pan, the Bird's-eye step and back at 90° is fine (ticket 18's and ticket 37's checks). (Wrong, it turned out: at rest it doesn't crash, but the Bird's-eye View is already off the map at 90° and 180°; below.)
- Ticket 37 noted "Bird's-eye targets off the map" on the build before it too, and filed them under ticket 22. So this may be older than today's work. Not compared against an older build.

## To find out first

- Whether the build before ticket 37 (1aef101) does the same from the same spot.
- How far the pan has to go: any pan, or only one that reaches the map's edge.
- The other angles (180°, 270°).

## Acceptance (draft)

- [x] At 90°, 180° and 270°, after a pan to each edge of the map, the step into a Bird's-eye View shows the map, and the step back returns to the view left (2026-12-06: all twelve 0.3 s pans, the four 2.5 s pans at 90° and at rest, both Bird's-eye Views. "Returns to the view left" as the game does at 0°: the step back keeps the cursor's place on screen, so after a pan that put Denam at the margin it comes back with Denam at the margin, on the map)
- [x] Nothing changes at Yaw Offset 0 (the same targets as the build before, at rest and after a pan each way, both Bird's-eye Views)

## Found (2026-12-06, statically)

Disassembly in `analysis/ticket43/` (`changeview.txt`, `f3993a0.txt`, `f399ad0.txt`).

- The view step works out its new target in ChangeView (`0x3988e0`), cursor path (no cell given):
  1. the cursor's cell (`0x2dc4a0`) projected through View build of the battle camera, so on the turned screen as shown, kept inside the margins (controller `+0x15c`, `+0x160`);
  2. `0x399ad0`, twice: the camera set up for the new view (eye from view, forward = table[view]), View build (turned), and the point at a screen position on the plane at the cell's height: A at the middle, B at the cursor's place. New target = cell − (B − A), so the cursor keeps its place on screen. Both A and B go through the turned new view, and B − A doesn't depend on the pivot: this part is right on a turned view;
  3. **the clamp, `0x3993a0`** (its only caller is ChangeView, `0x398b99`): the camera set up for the new view on the new target, View build (turned), then the map's box on screen from **four fixed corners** of the map's box (`0x2dc300`), the same four as the pan's box (`0x28a740`, ticket 22), and `0x28aa80` turns it into how far the middle of the screen is outside the margins (x, y);
  4. back in ChangeView, **only for the Bird's-eye Views**, those overshoots move the target along the **stock world axes**: right Bird's-eye (view 1) x −= k·x, z −= k·y; left (view 2) z += k·x, x −= k·y (k = `0xce4990`). Then the target is copied back (`0x398c5c`). The Default View gets no clamp.
- So a turned Bird's-eye step has ticket 22's flaw twice: the fixed corners aren't the outermost in a turned view (at 180° the box comes out inside out), and the shift is made along the stock axes, which a quarter turn points the other way or sideways on screen. That fits the targets ticket 37 read at rest on Denam: 20 cells off in x at 90° ((−0.57, 1.22, 6.51)), 23 in z at 180° ((23.44, 1.22, 31.16)), while 0° moves 0.36 ((19.14, 1.22, 8.50)).
- Nothing in it depends on where the pivot is, so it should be the same in the build before ticket 37, at rest as after a pan. A pan only changes how much of the clamp's error shows.

## Tested in the game: before the fix (2026-12-06, evening)

Build of this ticket's start (HEAD 4d97bb4, logged as `0.1.0-before-43`, `analysis/ticket43/dinput8-before-43.dll`). Session started 18:10; Almorica, save 001 (highlighted in the load list before the load was confirmed: `analysis/harness/t43-list.png`, `t43-confirm.png`), Denam's turn. Saves hashed before (`analysis/ticket43/saves-before.sha256`; `GAME-00000000.SAV` and `SYSTEM-00000000.SAV` differ from ticket 41's hashes because of ticket 44's travel autosave at 17:48, 001 is unchanged). Pictures in `analysis/harness/`, prefix `t43`.

Method: `analysis/ticket43/traced.sh` (Reset Camera, Focus Active, turn by keyboard, optionally a left-stick pan, then right stick left into the left Bird's-eye View and right back), with `clamp.gdb` printing at each view step the clamp's overshoots, the map's box on screen, the target before and after the clamp's shift, and A, B and the cursor's place on screen (gdb attached only for the step). The target and the cell under the middle of the stock and the turned view are read with `analysis/t37/under.py`.

- **0°, at rest (for comparison):** box L 47.67 R 432.33 T −320.86 B 224.56, overshoots (192.33, 455.86), inside the box: no shift. Target (19.50, 1.63, 8.50) → Bird's-eye (19.14, 1.22, 8.50) → back (19.00, 1.22, 8.00).
- **At rest, every turned angle** (`analysis/ticket43/b-*-rest.txt`, sheet `t43b-rest-sheet.png`, rows 90°, 180°, 270°: turned, Bird's-eye, back). The target before the clamp is right in all three (on Denam, within 0.36); the clamp then does this:

  | View | Box on screen (L, R, T, B) | Shift | Bird's-eye target | Bird's-eye shows | Back |
  |---|---|---|---|---|---|
  | 90° | 681, 161, 310, −46 (inside out both ways) | 20 cells in x | (−0.57, 1.22, 6.51) | the castle wall in the left third, backdrop under the middle | (17.42, 1.22, 1.05): not the view left, the map's edge |
  | 180° | 432, 48, 557, 67 (inside out both ways) | 23 cells in z | (23.44, 1.22, 31.16) | backdrop only | (17.42, 1.22, 15.95): not the view left |
  | 270° | −201, 319, −73, 337 (right way round by chance) | none | (19.50, 1.22, 8.14) | Denam in the middle, the map's edge a third of the way across, backdrop beyond (at 0° the clamp keeps the screen over the map) | (20.00, 1.22, 8.00) |

  So a pan isn't needed: at rest 90° and 180° are already off, and the step back then lands somewhere else too (the cursor is off the broken Bird's-eye screen, `cursor on screen (−2.02, −0.62)` at 180°, so the step back puts it at the margin).
- **After a pan at 90°, each way, 0.3 s and 2.5 s of left stick** (`analysis/ticket43/c-090-*.txt`, pictures `t43c-090-<way>-<ms>-1turned` … `-4back`). Every Bird's-eye View is off: the target lands 13 to 27 cells from where the cursor-keeping step put it. **How far the pan goes doesn't matter**: 0.3 s and 2.5 s give the same Bird's-eye target to the third decimal in every direction, because Denam is already at the screen's margin after 0.3 s, and the step keeps him there.

  | Pan at 90° | Target after the pan | Before the clamp | Bird's-eye target | Under the middle |
  |---|---|---|---|---|
  | up | (13.90, 1.65, 14.08) | (19.49, 1.22, 10.41) | (0.96, 1.22, 8.07) | the castle's edge, cell (0, 13) |
  | down | (25.10, 1.61, 2.92) | (19.51, 1.22, 6.60) | (−2.81, 1.22, 4.24) | no map |
  | left | (19.90, −0.33, 9.70) | (23.45, 1.22, 8.84) | (3.37, 1.22, 2.55) | cell (3, 2) |
  | right | (19.10, 3.60, 7.30) | (14.41, 1.22, 8.29) | (−6.23, 1.22, 34.04) | no map |

  The steps back land on (17.42, 1.22, 1.05), (15.34, 1.22, 3.13) or (12.05, 1.22, 6.42), never the view left. Ticket 18's run (`t18c-bird.png`, backdrop only) fits the right or down rows.
- **The other angles, after a 0.3 s pan each way** (`analysis/ticket43/c-180-*.txt`, `c-270-*.txt`, pictures `t43c-180-*`, `t43c-270-*`):
  - **180°: every Bird's-eye View is backdrop only**, all four ways. The box comes out inside out (left 432, right 48) and the target is moved 15 to 27 cells in +z: (18.93, 1.22, 31.16) down, (23.44, 1.22, 23.21) left, (23.44, 1.22, 39.11) right, (26.53, 1.22, 31.16) up.
  - **270°: no shift from the clamp** in three ways (the box comes out the right way round there), one small one (right: 0.45 in z, the wrong way). The Bird's-eye View then sits on the cursor-keeping target, which shows the map but with no clamp: after the right pan the turned middle is off the map's edge (target (23.45, 1.22, 8.61), "no map"), where at 0° the clamp would have kept the screen over the map.

## Answers to "To find out first"

- **How far the pan has to go:** no pan at all. At rest on Denam the Bird's-eye View is backdrop only at 180° and mostly backdrop at 90°; after any pan the same, and a 0.3 s pan gives the same result as a 2.5 s one. The fault is in the view step's clamp, not in the pan or the pivot.
- **The other angles:** 180° is off every time; 90° every time; 270° lands near the cursor by chance, but unclamped, so it can show the map's edge with backdrop beyond.
- **The build before ticket 37 (1aef101): the same fault, so it is older than ticket 37.** Restarted 18:52 with it (logged as `0.1.0-pre-37`, `analysis/ticket43/dinput8-pre-37.dll`; save 001 highlighted, `t43i-list.png`), same scripts, prefix `t43i-` (`analysis/ticket43/i-*.txt`). At rest the Bird's-eye targets are this ticket's start's to the third decimal: (−0.574, 1.225, 6.512) at 90°, (23.439, 1.225, 31.157) at 180°, (19.500, 1.225, 8.145) at 270°, and the steps back the same. After a 0.3 s pan (that build pans differently, about the target, so the pans end elsewhere): 90° right (−3.90, 1.22, 33.25), 90° down (−2.62, 1.22, 4.05), 180° up (26.53, 1.22, 31.16), all backdrop. The clamp moves the same way in both builds: the pivot of ticket 37 plays no part.

## Built (2026-12-06)

- `mod/src/keep_view.c` (view step's clamp): three calls redirected, found by two patterns (ChangeView's clamp `0x398b48`; the clamp's box call `0x3994b2`):
  - ChangeView's call to the clamp (`0x398b99`): for a Bird's-eye step, View build builds the battle camera's view stock (unturned) for the length of the call (`yaw_hold_stock`, `yaw.c`);
  - the clamp's call for the map's box (`0x3994cd`): on a turned view, the box around the map's corners turned back by the view's turn about the target the clamp set the camera on. The stock view of that box is the turned view of the map, and its four fixed corners are the outermost again;
  - ChangeView's copy of the moved target back (`0x398c5c`): the move it made along the stock axes, turned by the view's turn.
  - With no turn, in the Default View (no clamp), or with no move, each goes through as the game's own call.
  - Log: `keep view: view step clamp call at RVA 0x398b99 … hooked` at start, then `keep view: view step's clamp at N degrees: target (…), move (…) -> (…)` for each turned move (the first 40).
- Host check (`analysis/ticket43/step_test.c`, look-at views turned as `yaw.c` turns them, both Bird's-eye Views and the Default View, quarters and odd angles): the turned view of a point equals the stock view of the point turned back, the box on screen matches at quarter turns, and the turned view about T + R s equals the stock view about T + s: all to 2·10⁻¹⁴.
- Docs: `docs/camera-code.md` (where a view step puts the target; two patterns), ADR 0002 (a consequence line).

## Tested in the game: the fix (2026-12-06, evening)

Restarted 18:28 with this ticket's build (logged as `0.1.0-t43`, `analysis/ticket43/dinput8-after.dll`); save 001 highlighted in the load list before the load (`t43d-list.png`). Log: `keep view: view step clamp call at RVA 0x398b99 (analysis copy: 0x398b99), its box call at RVA 0x3994cd (0x3994cd) and the copy back at RVA 0x398c5c (0x398c5c) hooked`. Same scripts as before the fix, prefix `t43e-` (at rest) and `t43f-` (after a pan).

- **At rest on Denam** (`analysis/ticket43/e-*-rest.txt`):

  | View | Box on screen (L, R, T, B) | Bird's-eye target | Under the turned middle | Back |
  |---|---|---|---|---|
  | 0° | 47.67, 432.33, −320.86, 224.56 (the same as before) | (19.14, 1.22, 8.50) (the same) | cell (19, 8) | (19.00, 1.22, 8.00) (the same) |
  | 90° | 160.80, 681.23, −73.20, 337.14 (right way round) | (19.50, 1.22, 8.86) (before: (−0.57, 1.22, 6.51)) | cell (19, 8) | (19.00, 1.22, 9.00), turned middle cell (18, 9) as before the step |
  | 180° | 47.67, 432.33, 39.38, 584.80 | (19.86, 1.22, 8.50) (before: (23.44, 1.22, 31.16)) | cell (19, 8) | (20.00, 1.22, 9.00), turned middle cell (20, 9) as before the step |
  | 270° | −201.24, 319.20, −73.20, 337.14 (as before) | (19.50, 1.22, 8.14) (the same) | cell (19, 8) | (20.00, 1.22, 8.00), turned middle cell (20, 7) as before the step |

  Each Bird's-eye target is the cursor-keeping one (Denam within half a cell of the middle), the same distance from Denam as at 0°, and the step back lands within a cell of the view left, as at 0° (half a cell there). Sheet: `t43e-rest-sheet.png` (rows 90°, 180°, 270°: turned, Bird's-eye, back); before: `t43b-rest-sheet.png`.
- **After a 0.3 s pan each way, at 90°, 180° and 270°, and a 2.5 s pan each way at 90°: every Bird's-eye View shows the map** (`analysis/ticket43/f-*.txt`, pictures `t43f-<angle>-<way>-<ms>-1turned` … `-4back`, sheets `t43f-<angle>-sheet.png`). The Bird's-eye View's middle (turned) after each:

  | Pan | 0° (for comparison) | 90° | 180° | 270° |
  |---|---|---|---|---|
  | up | cell (17, 8) | (19, 10) | (21, 8) | (19, 6) |
  | down | (21, 8) | (19, 6) | (17, 8) | (19, 10) |
  | left | (19, 12) | the map's edge, x = 23.00 (half the screen is map, Denam on it) | (19, 4) | (14, 8) |
  | right | (19, 4) | (14, 8) | (19, 12) | the map's edge, x = 23.00 (as 90° left) |
  | 2.5 s at 90° | | up (19, 10), down (19, 6), left the edge (x = 23.00), right (12, 8) | | |

  - The two "edge" cases are the clamp at work: the cursor-keeping target was past the map's +x edge (23.45, and 26.24 after 2.5 s), and the clamp brought the middle back to the edge, its own limit (log: `view step's clamp at 90 degrees: target (23.453, 1.225, 8.844), move (0.000, −0.453) -> (−0.453, 0.000)`, the stock move turned a quarter; `t43f-090-left-300-3bird.png`). The game's clamp lets the middle reach the box's edge, as the pan's does at 0° (ticket 22).
  - Every other run needed no clamp move, so its Bird's-eye target is the cursor-keeping one: the clamp now leaves it alone where before it threw it 13 to 27 cells off.
  - **The step back** lands where the game's step back lands at 0°: the cursor keeps its place on screen, so after a pan that has put Denam at the margin, the Default View comes back with Denam at the margin, not on the panned view. At 0° the same: up-pan middle (13, 2), Bird's-eye (17, 8), back (16.82, 1.22, 5.82). Turned, e.g. 90° right: panned (16, 10), Bird's-eye (14, 8), back cell (15, 4) on the map; 180° up: back (22, 11); every back step lands on the map (before: the map's edge or 6 to 7 cells off the view left).
- **The right Bird's-eye View** (right stick right), at rest at 0°, 90°, 180° and 270°: the middle on Denam's cell (19, 8) each time, back on the view left ((19.00, 1.22, 9.00) at 90°, (20.00, 1.22, 9.00) at 180°, (20.00, 1.22, 8.00) at 270°, as with the left one). After a 0.3 s pan: 180° up (19, 10), 90° right (19, 3). Pictures `t43g-*`.
- **0° at rest, both Bird's-eye Views: the same targets as before the fix**, to the second decimal: left (19.14, 1.22, 8.50), right (19.50, 1.22, 8.14), back (19.00, 1.22, 8.00).
- **0° after a 0.3 s pan each way: the same as the build before the fix.** Restarted 18:47 with `0.1.0-before-43` (save 001 highlighted, `t43h-list.png`; `analysis/ticket43/h-000-*.txt`, pictures `t43h-*`). Bird's-eye and back targets, before = after to the second decimal: up (17.60, 1.22, 8.50) → (16.82, 1.22, 5.82); down (21.40, 1.22, 8.50) → (22.18, 1.22, 11.18); left (19.14, 1.22, 12.48) → (16.19, 1.22, 10.81); right (19.14, 1.22, 4.52) → (21.81, 1.22, 5.19); right Bird's-eye at rest (19.50, 1.22, 8.14). No `view step's clamp` line is ever logged at 0° (the hooks go through as the game's own calls).
- **State left (18:58):** game stopped, `dinput8.dll` removed from the game folder (`tor-free-camera.ini` and `.log` are still there), saves unchanged (hashed before and after: `analysis/ticket43/saves-before.sha256`, `saves-after.sha256`). Steam left running. Mod logs: `analysis/ticket43/mod-before.log`, `mod-after.log`, `mod-before-0deg.log`, `mod-pre37.log`.
- **Clips, before and after**, the same steps (Reset Camera, Focus Active, turn, 0.3 s pan, left Bird's-eye View, back): 90° right pan `t43-clip-before-090-right.mp4` / `t43-clip-after-090-right.mp4`, 180° up pan `t43-clip-before-180-up.mp4` / `t43-clip-after-180-up.mp4`, 270° right pan `t43-clip-before-270-right.mp4` / `t43-clip-after-270-right.mp4`.

## Not tested

- Maps other than Almorica. The fix uses the map's box the game gives, nothing of Almorica's.
- A view step with a cell given (ChangeView's other path, taken when the game, not the cursor, picks the point): it skips the clamp, so the fix doesn't touch it.
- Tickets 22, 37 and 41's own checks weren't rerun: the new code runs only inside a Bird's-eye step's clamp (three redirected calls that go through untouched elsewhere), and `yaw_hold_stock` is on only for the length of that call. The pans, Reset Camera and the cursor were used in every run above and behaved as in those tickets.
- A turn under way (between two Quarter Angles) during a view step: the box is then the box around the turned-back box, a little larger than the map's, so the clamp lets the middle a little further out. Quarter Turns take 0.3 s, so this is a narrow window.

## For the user's review

- Preview: https://claude.ai/artifact/CCQHAS3SotqZKXTpmGxez1 (its files are in `analysis/ticket43/preview/`). The clips to judge: `before-180-up.mp4` and `after-180-up.mp4` (the clearest), then the 90° right and 270° right pairs.
- In the game: a Battle on Denam's turn, B for the free cursor, T twice (180°), the left stick up briefly, then the right stick left: the Bird's-eye View shows the map around Denam; right stick right comes back. The same at rest, with R (90°) or T (270°), and with the right stick right (the other Bird's-eye View).
- Pictures for each acceptance point:
  - shows the map at every angle after a pan: `analysis/harness/t43f-bird-sheet.png` (after) against `t43c-bird-sheet.png` (before); per angle with the pan and the step back, `t43f-090-sheet.png`, `t43f-180-sheet.png`, `t43f-270-sheet.png`; at rest `t43e-rest-sheet.png` against `t43b-rest-sheet.png`; the log line of a clamp move turned, in `analysis/ticket43/mod-after.log` (`view step's clamp at 90 degrees …`);
  - the step back: the `-4back` column of the same sheets, with the 0° comparison `t43f-000-sheet.png`;
  - nothing at 0°: `analysis/ticket43/h-000-*.txt` (before) against `f-000-*.txt` (after), `analysis/ticket43/preview/zero-before.jpg` and `zero-after.jpg`.
- Found on the way, not this ticket's: a 2.5 s up-pan at 90° takes the turned view's middle off the map (`t43c-090-up-2500-2panned.png`, target (−7.48, 1.65, 35.47)), in both builds; why wasn't looked at. The Bird's-eye step from there is now fine. Not written up as a ticket.

## Comments

- 2026-12-06, the user, triage, on the dispatcher's recommendation of ready-for-agent: "ok go with your recommebdation".

- 2026-12-06, the user: "43 is good." Accepted, the step back as built included (the cursor keeps its place on screen).
