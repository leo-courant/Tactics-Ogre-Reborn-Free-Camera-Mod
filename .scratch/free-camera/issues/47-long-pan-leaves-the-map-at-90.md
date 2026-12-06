# 47: A long pan on a turned view takes the middle of the screen off the map

**What to build:** However long the left stick is held on a turned view, the middle of the screen stays over the map, as the game keeps it in the stock view.

Found by the agent on ticket 43 (2026-12-06), in passing.

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## What happens

- Almorica, save 001, view turned to 90°: holding the left stick up for 2.5 s moves the turned view's middle off the map. Picture: `analysis/harness/t43c-090-up-2500-2panned.png`.
- The same in the build before ticket 43's fix, so that fix neither caused nor cured it. Not looked into.
- Ticket 37 noted something like it at 180° ("After 0.9 s the turned view itself shows no map ... The stop is the game's own (ticket 22)"). So the game's own stop for the pan may be measured on the unturned view, as ticket 43 found for the view step's check.

## To find out first

- Where the game stops a pan in the stock view, and what that stop measures.
- The other angles and directions.

## Acceptance (draft)

- [x] At 90°, 180° and 270°, a 2.5 s pan in each direction stops no further from the map than the stock game's does at 0° (reworded 2026-12-06 by the agent: the stock game itself ends every 2.5 s pan with backdrop under the middle, so "map under the middle" would be stricter than stock; below). Stock at 0°: the middle's line of sight ends up to 5.76 units from the terrain. Turned, after the fix: up to 6.44 (90° up, unchanged by the fix: 6.51 before, the castle's top as at 0°); 180° and 270° up from 10.18 and 9.84 to 3.76 and 3.75
- [x] Nothing changes at Yaw Offset 0 (all four 2.5 s pans: the same end, the same box on screen, to the hundredth)

## Found (2026-12-06, agent on ticket 47)

**The ticket's premise is wrong: the stock game doesn't keep the middle of the screen over the map either.** Its pan clamp (`0x2925f0`, with `0x28aa80`, disassembly in `analysis/ticket47/clamp.txt`, `box.txt`) keeps the middle of the screen inside the bounding rectangle of the map's box on screen (`0x28a740`): with the margins (112, 104) added back, the clamp's test is L ≤ 240 + shift x ≤ R and T ≤ 135 + shift y ≤ B. The rectangle's top is the map box's top corner, at the height of the map's tallest point (Almorica: box (0, 0, 0)..(23, 12.25, 17), the castle's 30 steps). So at 0°, stock (the mod passes everything through there), a 2.5 s pan up ends on backdrop with the castle top in the corner, exactly as the ticket's 90° picture does, and 2.5 s down, left and right end on backdrop too.

Measured with a trace build (`TORFC_TRACE_PAN=1`: each pan frame logs the clamped shift, the target, the pivot and the box the clamp used; `analysis/ticket47/dinput8-trace-before.dll`). Almorica, save 001 (highlighted before the load: `analysis/harness/t47-list.png`), Denam's turn; Reset Camera, Focus Active, Quarter Turn, left stick held 2.5 s (`analysis/ticket47/panrun.sh`, measure `analysis/ticket47/measure.py`). The middle of the screen as a point on the ground plane at Denam's height (the turned view's pivot; at 0° the stock line of sight), how far that point is outside the map's footprint, and how far the middle's line of sight passes from the map's terrain (Almorica's cell columns, `analysis/t37/almorica-heights.txt`):

| Pan | 0° (stock) | 90° | 180° | 270° |
|---|---|---|---|---|
| up: off the footprint / from terrain | 19.94 / 5.76 | 19.93 / 6.51 | 19.42 / **10.18** | 18.69 / **9.84** |
| down | 4.52 / 1.58 | 4.48 / 1.59 | 7.05 / 3.48 | 7.48 / 3.48 |
| left | 5.52 / 2.21 | 2.10 / 0.33 | 2.50 / 1.58 | 5.10 / 0.01 |
| right | 2.52 / 0.32 | 5.90 / 2.78 | 5.50 / 0.71 | 2.90 / 1.89 |

Pictures `analysis/harness/t47a-<angle>-<way>-2panned.png`, sheet `t47a-sheet.png` (rows up, down, left, right; columns 0°, 90°, 180°, 270°). Every pan, stock included, stops where the middle reaches the edge of that rectangle; ticket 22's fix (the box around all eight corners on a turned view) makes the turned clamp the same rule. The 90° up pan of the ticket ends 7.48 and 18.47 cells past the map's edges, the stock 0° up pan 7.48 and 18.48: the same place, mirrored.

**What is really different at a turned view: 180° and 270° up end about 10 units from any terrain, where 0° ends 5.8 from it.** The rectangle's top is the box's top corner, which in the stock view is the far corner, where Almorica is built tall (the castle). A turned view's far corner is the map's low front (heights 3 and 4 at 180° and 270°), so the box's top there is 9 to 11 units of empty air, and the pan runs on into it.

## Built (2026-12-06)

- `mod/src/keep_view.c`, `screen_box_hook` (the pan clamp's box on screen, ticket 22's hook): on a turned view the box around the eight corners is cut down to the box around the map mesh's own shape. Once per mesh the mod keeps the highest and lowest vertex of each column of the mesh (x and z bucketed by a quarter cell; Almorica: 1111 points from 9810 vertices) and projects them each pan frame with the game's own function. Any linear measure of a column is largest at its top or foot, so those points stand for the whole mesh. With no turn the hook goes through as before. The mesh comes from `hidden_sides_map_mesh` (new, `hidden_sides_hook.c`). Log, once per map: `keep view: the map's shape for the pan's box on a turned view: N points ...`.
- Analysis switch kept: `TORFC_TRACE_PAN=1` in the game's environment logs each pan frame (`docs/mod.md`).
- Docs: `docs/camera-code.md` (the clamp's exact rule; the box's top at a turned view).
- Why not more: the stock rule (the middle inside the rectangle of the map on screen) still lets a pan end on backdrop at every angle, 0° included, as before; the fix makes a turned view's rectangle the map's own, as the stock view's happens to be at Almorica.

## Tested in the game (2026-12-06, evening)

Session 23:23 to 23:47, game muted, save 001 highlighted in the load list before each load (`analysis/harness/t47-list.png`, `t47b-list.png`, `t47d-list.png`). Saves hashed before and after: unchanged (`analysis/ticket47/saves-before.sha256`, `saves-after.sha256`; save folder backed up in `analysis/ticket47/save-backup/`). Steam was already running and was left running.

- Before: build of this ticket's start plus the trace (`analysis/ticket47/dinput8-trace-before.dll`), pictures `analysis/harness/t47a-<angle>-<way>-2panned.png`, sheet `t47a-sheet.png`, traces `analysis/ticket47/t47a-*.trace`, log `mod-before.log`.
- After: this ticket's build (`analysis/ticket47/dinput8-after-trace.dll`, the same bytes as the committed source builds), pictures `t47c-<angle>-<way>-2panned.png`, sheet `t47c-sheet.png` (rows up, down, left, right; columns 0°, 90°, 180°, 270°), traces `t47c-*.trace`, log `mod-after.log`.
- Line of sight from the terrain (and the ground point outside the footprint), after the fix:

  | Pan | 0° | 90° | 180° | 270° |
  |---|---|---|---|---|
  | up | 5.76 (19.94) as before | 6.44 (19.28) | 3.76 (5.52), was 10.18 (19.42) | 3.75 (5.49), was 9.84 (18.69) |
  | down | 1.58 (4.52) as before | 1.59 (4.48) | 2.21 (5.05), was 3.48 (7.05) | 3.48 (7.48) |
  | left | 2.21 (5.52) as before | 0.33 (2.10) | 1.58 (2.50) | 0.01 (5.10) |
  | right | 0.32 (2.52) as before | 2.78 (5.90) | 0.71 (5.50) | 1.89 (2.90) |

  At 180° and 270° a pan up now stops with the map's edge in the lower part of the screen, as 0° stops with the castle's top in the corner (`t47c-up-row.png` against `t47a-up-row.png`).
- The left Bird's-eye View at 180°, 2.5 s each way (up, right, down, left in turn), then back to the Default View: every stop shows the map's edge on screen, the step back lands on the map (`analysis/harness/t47e-bird-sheet.png`). Not compared with 0°.
- A menu slip during the first after-run (the battle menu's System Menu, then Exit Game) quit the game; nothing was saved (hashes unchanged), and the runs were redone from a fresh load with a check that the camera is on Denam before each pan (`analysis/ticket47/panrun.sh`, `allruns.sh`).
- State left: game stopped, `dinput8.dll` removed from the game folder (`tor-free-camera.ini` and `.log` still there).

## Not tested

- Maps other than Almorica. The fix uses the loaded mesh, nothing of Almorica's; a map whose mesh isn't found keeps ticket 22's box.
- 0° itself is untouched by design, so a stock map whose far corner is low still lets the stock view's pan run into air above it, as the game always has.

## For the user's review

- Preview: https://claude.ai/artifact/C88VwusmQ2QnmyjGibz4yy (files in `analysis/ticket47/preview/`). Look first at 180° up and 270° up, before and after, against 0° up.
- In the game: a Battle on Denam's turn, B for the free cursor, T twice (180°), hold the left stick up for a few seconds: the pan stops with the map's near edge still on screen (before: backdrop only). The same with T once (270°). At 0° and 90° a long pan up ends as before, with the castle's top in a corner.
- The decision this leaves to you: the stock game's own limit (the middle may end over backdrop at every angle) is kept. Keeping the middle of the screen over the map itself would be a stricter rule than the game's, at 0° too; not built.

## Comments

- 2026-12-06, the user, after the dispatcher pointed at the two pictures that changed (pan up at 180° and 270°): "ok it's good. move on". Accepted. The stricter rule (the middle of the screen always over the map) was not asked for; the game's own rule stays.
