# 50: The bg021 sky ruins get ticket 34's floating base

**What to build:** The `bg021` sky-ruin maps (`_01` to `_04`, `_06`, `_99`) are floating islands, but ticket 34's floating test calls them ground. They get ticket 34's base (a flat, closed base per island) like the other floating maps.

Found by the agent on ticket 46 (2026-12-07): only `bg021_05`'s mesh is treated as floating. On the others, new walls go down to the map's lowest point instead of ending under each column; the see-through tiles hid that before ticket 46, and now the walls hang as long uneven curtains under the island at 180° (ticket 46's page, `analysis/ticket46/page/img/bg021_01_c0_t00-180-after.jpg`).

**Blocked by:** none

**Status:** done (2026-12-07), accepted by the user (the flat base); the crumbling rocks come back in ticket 54

## Notes

- The fix is likely in ticket 34's floating test (why these islands don't pass it), not a per-map list (no manual per-map steps).
- The user's painted tiles on `bg021_01`, `_03`, `_04` include see-through ones (ticket 46); painted tiles always win, so a base built under them must not change them.
- Comes after ticket 48 in the game lane if both are ready (both change `mod/src/hidden_sides.c`).

## Why they failed the floating test (2026-12-07)

- Ticket 34's test (`build_bottoms`) counts the map's outer +x and +z edge columns (one a whole cell, only those at the map's own edge) and calls the map floating when more than half of them end more than a step above the mesh's lowest point.
- The sky ruins' outer walls all end at **one** depth, and that depth is the mesh's lowest point: the islands have flat bottoms in the game's own mesh. So the test sees an edge that "reaches the ground" nearly everywhere: `bg021_01` 3 of 40 columns hang, `_02` 2 of 42, `_03` and `_04` 2 of 50, `_06` 5 of 62, `_99` 0 of 43. `bg021_05` (the same map as `_06`, but with columns ending at different depths: feet 0 to 25 steps) scores 57 of 62 and floated already.
- As ground maps, each cell's underside is the lowest point, so the new back walls of bridges and overhangs (cells whose own sides end on nothing above the lowest point: 9 to 60 a map) hung to the lowest point as open curtains, and the rock-point lattice of the game's fringe was mirrored part-way down.
- Forcing these maps through the floating path (an analysis switch in a copy, `analysis/ticket50/src/`) gives exactly ticket 34's look: a flat, closed base per island (`analysis/ticket50/look/`).

### Features looked at (census of all 394 map files, `analysis/ticket50/tools/stats.sh`, `tab.py`)

None of these separates the bg021 maps from the ground maps: the lowest top's height above the lowest point (ground maps reach 24 steps, `bg120_05`), the edge's thickness (ground maps up to 24 steps), interior holes, cells hanging on nothing (`bg105_*` ground maps have up to 88), cells hanging over nothing at all below.

What does separate them is how the edge **ends**: on the floating islands the edge's foot tile is the game's rock points, mostly cut out; on the ground maps it is earth with a thin zig-zag cut out (at most 7% of its texels). Per map, the share of edge columns whose foot tile is more than half cut out:

| Maps | Edge columns ending in rock points |
|---|---|
| the 16 floating maps | 92% to 100% (`bg021_05` 89%), but `bg206_01` 0% (a story room with a deck of 15 columns, all hanging: it floats by the first test) |
| `bg021_01`, `_02`, `_03`, `_04`, `_06`, `_99` | 84% to 100% |
| ground maps | 0%, but `bg215_01` 5% (2 of 41) and `bg120_05` 100% |

`bg120_05` is a tower standing in the sky whose walls all reach its foot: no cell hangs on nothing, so ticket 34's rule, once in, finds nothing floating and builds it exactly as today (checked byte for byte below).

## What was built (2026-12-07)

- **`mod/src/hidden_sides.c`, `build_bottoms`:** the test gains a second way in. With the cut-out mask, the map floats if more than half of its edge columns end in rock points (`rock_point`: a foot triangle on the outermost plane with more than half of 153 sample texels cut out). The first test is unchanged; the second is or'ed in before the existing `goto settle`. Everything after it (the cells that hang, round 8's base, ticket 48's cuts) is ticket 34's code as it was, and a map that passes only the new way and has no cell hanging on nothing above the lowest point still settles as ground. The change is contained: one new function (`rock_point`, 18 lines, above `build_bottoms`), a counter and a loop in the edge loop, and one condition. For ticket 46 round 2's port: nothing else in the file changed.
- **No per-map list:** which meshes float is asked of the generator as before (`meshes.py floating`: 22 meshes now, the 16 and the 6), and the export writes their masks (the bg021 ones were already exported for ticket 46, so the exported set is the same 56 masks). Without a mask these maps are built as ground maps, as before.
- **`docs/hidden-sides-build.md`, step 12:** the floating test and the maps it covers.
- **The editor** builds with the same generator and the same masks, so it shows the base on these maps and its Base tool (ticket 48) works on them. Not run headless here.

## Checks

### Census (`analysis/ticket50/tools/census.sh`, `census/census.txt`)

Today's generator (git HEAD) against the new one on all 394 map files, compared on the new faces, the 0° set, the hide list, the turned flags, the stats line and the shows: once without a mask, once with the map's own mask, once with the mask and the user's edits file for its mesh. **388 are byte for byte the same in every run.** The 6 that differ are exactly `bg021_01`, `_02`, `_03`, `_04`, `_06` and `_99`, and only with their mask. The 16 floating maps and every ground map are unchanged, `bg120_05` included. Sanitizers (`SAN=1`): no error on `bg021_01`, `_04`, `_06` and `bg120_05`, output identical.

### Ticket 34's checker (`analysis/ticket34/r8/build/check`, numbers only; `tools/chk.sh`, `tools/sum.py`)

The bg021 maps with the user's painted tiles (the export's merged files: `bg021_04` takes `bg021_03`'s, `bg021_06` `bg021_05`'s), before (today's mod, with the mask as the game has it since ticket 46) → after; turned views summed (90°, 180°, 270°), 1920×1080, the same frame for both. `bg021_05` is unchanged (control).

| Check | bg021_01 | bg021_02 | bg021_03 | bg021_04 | bg021_05 | bg021_06 | bg021_99 | all |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| missing | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 |
| flatbad | 0 → 0 | 0 → 0 | 0 → 0 | 70 → 0 | 0 → 0 | 0 → 0 | 16 → 0 | 86 → 0 |
| flatdev | 0 → 0 | 0 → 0 | 0 → 0 | 108 → 0 | 0 → 0 | 0 → 0 | 32 → 0 | 140 → 0 |
| runbad | 0 → 0 | 0 → 0 | 0 → 0 | 22 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 22 → 0 |
| cornbad | 0 → 0 | 0 → 0 | 0 → 0 | 8 → 0 | 0 → 0 | 0 → 0 | 2 → 0 | 10 → 0 |
| tri1 | 0 → 0 | 0 → 0 | 0 → 0 | 40 → 0 | 2 → 2 | 2 → 2 | 0 → 0 | 44 → 4 |
| tri1base | 0 → 0 | 0 → 0 | 0 → 0 | 40 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 40 → 0 |
| gaps | 113 → 0 | 120 → 8 | 130 → 5 | 160 → 7 | 14 → 14 | 327 → 16 | 99 → 37 | 963 → 87 |
| gap px | 7,778 → 0 | 5,915 → 870 | 6,096 → 1,008 | 14,817 → 1,223 | 315 → 315 | 8,547 → 286 | 30,800 → 10,370 | 74,268 → 14,072 |
| holes | 10,356 → 0 | 683 → 221 | 1,414 → 0 | 17,593 → 0 | 8,703 → 8,703 | 16,382 → 8,200 | 20,580 → 6,776 | 75,711 → 23,900 |
| slits | 0 → 0 | 0 → 0 | 250 → 250 | 986 → 0 | 40 → 40 | 122 → 0 | 0 → 97 | 1,398 → 387 |
| loose | 10,105 → 0 | 7,537 → 0 | 12,670 → 653 | 24,481 → 709 | 0 → 0 | 9,588 → 0 | 1,001 → 1,001 | 65,382 → 2,363 |
| stilt px, stilt area, teeth | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 |
| bare | 11,864 → 11,864 | 11,167 → 11,164 | 24,822 → 24,513 | 69,323 → 27,625 | 9,907 → 9,907 | 9,427 → 9,381 | 102,628 → 11,673 | 239,138 → 106,127 |
| seeinto | 72,441 → 28,955 | 166,846 → 42,220 | 217,350 → 99,379 | 92,713 → 53,891 | 49,348 → 49,348 | 228,187 → 49,125 | 76,014 → 54,171 | 902,899 → 377,089 |
| changed px at 0° | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 | 0 → 0 |

Without the painted tiles the numbers are the same but for the painted maps' before columns (`analysis/ticket50/tmp/sum.md`). For scale, ticket 34's 16 accepted maps: gaps 83 (5,860 px), holes 44,657, slits 3,092, loose, stilts and teeth 0. Fins rise 878,187 → 998,638 (walls where there was sky, as in round 8).

What remains, with place (`analysis/ticket50/gaps/`, crops `tmp/gapcrops.jpg`):
- **Gaps:** mostly notches at a block's top edge (`top` kind, 20 to 540 px), as on the accepted maps. The largest three (600, 542 and 276 px on `_04` 270°, `_03` 270°, `_02` 90°) are the openings of the game's own small stone arches, sky seen through a doorway: correct.
- **Holes:** `bg021_06` 8,200 px, the same kind and size as `bg021_05`'s accepted 8,703 (round 8: a slot between two tall columns closed at its top by a deeper base behind); `bg021_02` 221 px; `bg021_99` 6,776 px (the debug map).
- **Loose:** 653 px on `bg021_03`, 709 on `bg021_04` (from 12,670 and 24,481).
- **Slits:** `bg021_03`'s 250 px as before; 97 new px only on `bg021_99`.

### Nothing accepted gets worse

- **0°:** 0 changed pixels on all 7 bg021 maps offline (checker), and stock in the game (below).
- **The 16 floating maps and the ground maps:** byte for byte (census).
- **Painted tiles:** applied as before (`hstest` with the export's merged files, before/after): `bg021_01` 235 applied 0 missed; `bg021_03` 225/17; `bg021_04` 167/75; `bg021_06` 42/0; `bg021_05` 42/0; `bg021_99` 0/0. Painted tiles always win, as before.
- **Frame budget:** turned views draw 24,006 (`_99`) to 170,307 (`_06`) new vertices, 0.9 to 6.1 MB a frame, under ticket 34's 12 MB (`bg021_05` stays 227,730, 8.2 MB). Build time offline 0.06 to 0.34 s, `bg021_06` 0.59 s (was 0.02 to 0.15 s); in the game on the worker thread.

## In the game (2026-12-07, one session)

- Save folder and Almorica's map files backed up first (`analysis/ticket50/game/save-backup`, `bg-backup`, `saves-before.sha256`, `bg-before.sha256`), and the game's log and settings file. `bg021_01_c0_t00.dat` copied over `bg003_01_c0_t00.dat` and `_t20.dat`; the new DLL (`analysis/ticket50/build/dinput8.dll`) and `analysis/ticket50/export/` (made by `meshes.py export` with the new generator) as `tor-free-camera-edits/`. Muted.
- Load list with 001 highlighted: `analysis/harness/t50-list.png`.
- Log (`analysis/ticket50/game/mod-game.log`): "a floating map (ticket 34): base built; a turned view draws 127053 new vertices and leaves out 0 of the game's 3780 triangles, the Default View draws 40017 new vertices"; "235 painted tiles and 0 cuts of the base applied"; built in 474.9 ms on the worker thread. The same counts as `hstest` offline.
- Shots at the four Quarter Turns: `analysis/harness/t50-on-000.png`, `-090`, `-180`, `-270` (grid `analysis/ticket50/game/on-grid.jpg`), and 180° panned down to the base, `t50-on-180-pan.png`: closed, flat-bottomed, no curtain or lattice, as offline.
- 0°: Hidden Sides off against on (`hs.py`), same session: 19,815 px differ, all in the help ticker, sprites and cursor (`game/diff0-off2-on2.png`); off against off 34,030 px.
- Afterwards: game stopped; Almorica's files restored (hashes match), the saves' hashes unchanged, `dinput8.dll` and `tor-free-camera-edits/` removed, the game's log put back (`tor-free-camera.ini` unchanged).

## Preview

Private artifact: https://claude.ai/artifact/FSVTgcSEQ1dhVQ7Sc8QR6k (source `analysis/ticket50/page/index.html`, built by `tools/page.py` from `tools/page-body.html`): before/after at 90°, 180°, 270° with yellow sky for the 6 changed maps, `bg021_05` for comparison, the checker table, the gaps, the game shots. Renders: `analysis/ticket50/look/MAP-{headu,newu}-YAW.jpg` (with painted tiles), page copies in `analysis/ticket50/page/img/`.

## For the user

- Look at the preview's pictures: the sky ruins at 90°, 180° and 270° now close in a flat base like the other floating maps. Bridges and overhangs are filled down to the base on turned views, as round 8 does everywhere. If a map reads too blocky, the editor's Base tool (ticket 48) now works on these maps.
- `bg021_99` changes too, but it is the unused debug map, never in a Battle.
- Only `bg021_01` was run in the game; `_02`, `_03`, `_04` and `_06` were checked offline.

## Comments

- 2026-12-07, the user, on the preview (`bg021_06` at 90°, before and after): "i never had an issue with the crumbling rocks, especially at the bottom it looks great. and if theyre in the middle of a wall I can always just change the texture anyways, so I don't get the point of this ticket. It feels like it was wasted effort. The fix for the jagged edges, though, is great." Dispatcher: the flat, closed bottom stays wanted; the crumbling rock fringe that hung along the bottom before is missed (round 8 of ticket 34 drops rock points on the bottom row, here and on the other floating maps). Asked the user whether to bring the fringe back along the bottom of the flat base.
- 2026-12-07, the user: "yes bring the crumbling rocks back". The flat base stays; the fringe along its bottom is ticket 54, on every floating map.
