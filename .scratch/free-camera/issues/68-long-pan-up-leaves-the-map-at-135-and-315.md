# 68: A long pan up leaves the map at 135° and 315°

**What to build:** At a resting diagonal, a long pan stops no further from the map than the stock game's does at 0°, as ticket 47 made it at 90°, 180° and 270°.

Found by ticket 64 (2026-12-07), checking ticket 47 at the diagonals now that the view rests at any angle.

**Blocked by:** none. Game lane: changes `mod/src/keep_view.c` and runs the game.

**Status:** done (2026-12-07), accepted by the user

## What was found

Almorica, save 001, Denam's turn: Reset Camera, Focus Active, the Yaw Offset set with `tools/memscan/yaw.py`, the left stick held 2.5 s. How far the middle of the screen's line of sight passes from the terrain, in world units (ticket 47's measure; stock at 0°: 5.76 for up, the largest of its four):

| Pan | 45° | 135° | 225° | 315° | 20° |
|---|---|---|---|---|---|
| up | 1.21 | **9.15** | 0.57 | **8.92** | 0.65 |
| down | 0.01 | 0.00 | 0.50 | 0.01 | 1.41 |
| left | 0.00 | 0.00 | 0.00 | 0.01 | 3.84 |
| right | 0.01 | 0.00 | 0.00 | 0.00 | 0.01 |

Numbers: `analysis/ticket64/pans.txt` (script `analysis/ticket64/panmeasure.py`, reading the camera from the running game). Pictures: `analysis/harness/t64-p-up-135.png` and `t64-p-up-315.png` show only backdrop; `t64-p-up-0.png` (stock) shows the castle's top in the corner.

## Why (reading, not traced)

The game's clamp keeps the middle of the screen inside the rectangle around the map on screen (ticket 47). The rectangle's top is the highest point of the map on screen: Almorica's castle top, 12.25 units up, which shows on screen as if it stood about 20 cells further back. At 0° the castle is the far corner, so the middle stops near it. At 135° and 315° the castle is the map's left or right side, so its top sets the rectangle's top at one side of the screen while the middle's line of sight runs on 9 units past the far edge.

## Open

A rule that keeps the middle near the map whatever stands at the screen's sides (for example the map's outline on screen instead of its rectangle) changes what a long pan shows at every angle, stock 0° aside. That is a design choice for the user.

## Built (2026-12-07)

The rule decided in Q18: on a turned or tilted view, a pan's limit is the map's outline on screen, not its rectangle.

- `mod/src/keep_view.c`, `outline_cut` (called from the pan's camera update hook, after the game's own clamp): the shift is cut so the middle of the screen's line of sight still meets the map. The map (the game's mesh and the new faces a turned view draws) is projected onto the plane square to the turned line of sight; the middle is the pivot's point there; a shift moves it linearly (the push `turned_push` gives, times mode 4's t × k, k the game's global at `0xce4990`, found through the camera update's own load of it at `+0x45f`). Then:
  - the middle ends over the map: the game's shift stands;
  - it was over the map and the shift would take it off: it goes to the nearest point of the map's outline instead (so a pan pushed across an edge slides along it, at most twice the frame's shift away);
  - it was already off the map (the game's own moves can leave it so): it may come closer or keep its distance, not go further off.
  - At 0° with no tilt nothing runs (the game's own pan, as before). No map, or the scale not found: the game's shift stands (logged at start).
- The pan's box (ticket 47's map shape) now also takes the turned view's new faces, so the game's rectangle always holds the outline and the two never pull against each other.
- `mod/src/hidden_sides_hook.c`/`.h`: `hidden_sides_turned_faces` (new), the new faces a turned view draws with the current mesh.
- Log: at start `keep view: mode 4's scale at RVA 0xce4990 ...; a turned view's pan stops at the map's outline`; the first three turned pan frames `keep view: pan move X along the push ...; the outline's model says X` (they matched to the 4th decimal in the game: 0.3494 and 0.3494, k 0.0442); each time a pan reaches the edge `keep view: pan held at the map's outline at N degrees ...` (first 60). With `TORFC_TRACE_PAN=1`, each pan frame adds `pan: outline: middle D from the map, after the game's shift D'`.
- Docs: `docs/camera-code.md` (the pan section: the map's outline at a turned view), `docs/mod.md` (the log lines).

## Checked offline

`analysis/ticket68/outline_test.c` compiles `keep_view.c` on the host with stubs and Almorica's real mesh (`analysis/editor/game/tor-free-camera-mesh-9810-cc27940e.bin`): a camera on Denam, turned by 20, 45, 90, 135, 180, 225, 270, 315°, panned 150 frames each way as mode 4 moves it. With the cut, every one of the 32 pans ends with the middle's line of sight on the map (0.000); without it they end 2.8 to 20.5 units off (no rectangle modelled). Output `analysis/ticket68/outline_test.txt`.

## Tested in the game (2026-12-07, 22:39 to 23:08)

Build `0.1.0` from this commit's source (copy `analysis/ticket68/dinput8-tested.dll`, sha256 dc4612c1...), the user's `mod/edits/` exported as `make install` does. Muted, save 001 highlighted in the load list before each load (`analysis/harness/t68-list.png`, `t68b-list.png`), Almorica, Denam's turn, with `TORFC_TRACE_PAN=1`. Two runs: the first build differed only in when the "pan held" log line is written (it logged a hold once per session, not once per pan); its 32 pans measured the same as the second run's to the hundredth. Everything below is from the second run, the committed bytes. Scripts `analysis/ticket68/pan.sh` (Reset Camera, Focus Active, set the angle with `yaw.py`, raise the Tilt with the real input if asked, left stick 2.5 s, screenshot, measure with ticket 65's `panmeasure.py`), `clip.sh`. Logs `analysis/ticket68/mod-run1.log`, `mod-run2.log` (per-frame trace lines taken out), numbers `pans-30.txt`, `pans-45.txt`.

How far the middle of the screen's line of sight ends from Almorica's terrain (ticket 47's measure; stock 0° up: 5.76), before (tickets 64 and 47) → after:

| Pan | 45° | 135° | 225° | 315° | 20° | 90° | 180° | 270° |
|---|---|---|---|---|---|---|---|---|
| up | 1.21 → 0.01 | **9.15 → 0.00** | 0.57 → 0.00 | **8.92 → 0.01** | 0.65 → 0.00 | 6.44 → 0.01 | 3.76 → 0.00 | 3.75 → 0.01 |
| down | 0.01 → 0.01 | 0.00 → 0.00 | 0.50 → 0.00 | 0.01 → 0.01 | 1.41 → 0.01 | 1.59 → 0.02 | 2.21 → 0.02 | 3.48 → 0.02 |
| left | 0.00 → 0.00 | 0.00 → 0.00 | 0.00 → 0.00 | 0.01 → 0.00 | 3.84 → 0.02 | 0.33 → 0.01 | 1.58 → 0.01 | 0.01 → 0.01 |
| right | 0.01 → 0.00 | 0.00 → 0.00 | 0.00 → 0.00 | 0.00 → 0.00 | 0.01 → 0.00 | 2.78 → 0.02 | 0.71 → 0.01 | 1.89 → 0.01 |

(The measure uses the map's cell columns, which the mesh follows to about 0.02.) Pictures `analysis/harness/t68-p-<angle>-<way>.png`; before: `t64-p-<way>-<angle>.png` and `t47c-<angle>-<way>-2panned.png`. Every one of the 32 ends with the map's edge at the middle of the screen, and each logged a `pan held` line (51 in `mod-run2.log` with the tilted pans, the clip and the Bird's-eye run).

- **Tilt 45°** (raised with L2 + right stick up), at 90°, 180°, 270°, 135° and 315°, each way: all 20 end 0.00 to 0.02 from the terrain (`pans-45.txt`, pictures `t68-t45-<angle>-<way>.png`). Before (ticket 65, tilt 45): up to 6.53 at 90° up.
- **Sliding along the edge:** clip `analysis/harness/t68-clip-135.mp4` (135°: up 2.5 s, right 1.5 s, down 2.5 s). Up stops with the far edge in the middle; right slides the middle along the edge, round the castle to the map's right side; down slides it down that side to the foot of the castle wall, where it stops. The map is on screen throughout.
- **Bird's-eye View after the 135° up pan** (ticket 43): the right Bird's-eye View shows the map around Denam, and the step back returns to the turned view (`t68-bird-1pan.png`, `-2bird`, `-3back`).
- 0° was not run (nothing there changes: the cut runs only when the view is turned or tilted).

**State left:** game stopped (I started both runs; `tor.sh status` said not running before each; no one else's game ran). `make uninstall`, then the game folder's `tor-free-camera.ini` and `tor-free-camera.log` put back as they were (`analysis/ticket68/game-ini-before.ini`, `game-log-before.log`). Saves hashed before and after: unchanged (`analysis/ticket68/saves-before.sha256`, `saves-after.sha256`). `mod/edits/` read only. Steam left running. Disk: 81 GB free throughout.

## Not tested

- Maps other than Almorica. The rule uses the loaded mesh and the turned view's faces, nothing of Almorica's.
- **A map in separate pieces** (a floating map whose parts don't touch on screen, if there is one): the middle can't cross a gap of backdrop between two pieces with the left stick, since the rule keeps it over the map. The cursor's own following still moves the camera there. Not seen on Almorica; not looked for on the sky maps.
- A pan during a turn under way (between two angles): the same rule, measured on the frame's rotation.

## For the user's review

- Preview: https://claude.ai/artifact/UUBiCu5A8gxJiei1U4BDDN (files in `analysis/ticket68/page/`). Look first at the 135° and 315° up pair at the top, then the clip.
- In the game: a Battle on your turn, B for the free cursor, turn the view to a diagonal (hold L2 and the right stick, or Tab + mouse), then hold the left stick up for a few seconds: the pan stops with the map's far edge in the middle of the screen, where it used to run on into backdrop. The same at R / T (90°, 270°) or 180°, in every direction, and with the camera raised.
- What feels different from before: at 90°, 180° and 270° too, a long pan now stops with the map's edge in the middle, a little sooner than before (the old stop was up to 6.4 units further out). At 0° the game's own pan is unchanged, so there a pan up still ends with the castle top in a corner.

## Comments

- 2026-12-07, the user said yes to the dispatcher's recommendation (Q18): a pan's limit follows the map's real outline on screen, not its rectangle, so a pan never leaves only backdrop, at every turned angle (90°, 180°, 270° included). Game lane: after 66.

- 2026-12-07, the user: "68 accepted". Accepted as built: the pan stays strictly on the map's outline. The question about maps in separate pieces (the dispatcher's Q35, recommended: keep it strict) was not answered; reopen if a floating map shows the problem.
