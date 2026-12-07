# 46: Half-transparent tiles higher up the new walls

**What to build:** A new wall shows no cut-out (half-transparent) tile except where the game's own fringe would: no lattice of holes part-way up a wall.

Found by the agent on ticket 34's round 3 (2026-12-06). Written as its own ticket because the fix changes which tile every new wall takes, on ground maps too.

**Blocked by:** 34 (dispatcher, 2026-12-06: both change which faces and tiles the generator builds)

**Status:** in progress (2026-12-07), review round 2: offline previews first, beside ticket 48

## What is known

- Some tiles the generator borrows for new walls are transparent between their points (the stalactite fringe tiles). The game cuts those texels out, so a wall that takes such a tile above its lowest row has holes to the sky.
- Ticket 34's round 2 pictures didn't cut out transparent texels, so they hid this; round 3's do. With the cut-out, today's deep walls on floating maps show as a lattice of holes.
- Ticket 34's round 3 rule keeps cut-out tiles to a wall's lowest row on floating maps. They remain higher up on `bg111_01`, `bg111_08` and `bg111_11` at 180° (fewer than today).
- Not known: how many ground maps have such tiles in new walls, and how it looks in the game (only offline renders so far). The editor's own preview may or may not cut the texels out; if it doesn't, the user has been painting without seeing these holes.

## To find out first

- A census over all map files: new-wall tiles with transparent texels above the lowest row, per map.
- One such wall seen in the game.
- Whether the editor shows the holes.

## Census (2026-12-07, agent)

Over all 394 map files (`analysis/ticket46/`, tool `src/cut46.c`, numbers in `census/today.tsv`, per map in `census-table.tsv`). For every new wall triangle, points on a 16 × 16 grid per tile are looked up in the map's cut-out mask (`meshes.py cutout`). A cut-out point is:

- **mirror**: the game's own face behind the wall (its far side, or a rounded corner) is cut out at the same point: a window, an arch, the fringe. Legit.
- **end**: no face behind it, a game face above, and no wall row below in the same column: a fringe hanging at a wall's foot. Legit.
- **hole**: anything else: the sky through a wall where the game shows none.

Pixels are counted on renders at 90°, 180° and 270° (1920×1080, cut-outs see-through, sky yellow), summed.

| Maps | Maps with holes | Tiles of holes | Hole pixels | Of them sky |
|---|---|---|---|---|
| Battle maps on the ground | 34 | 422 | 423,648 | 278,751 |
| Floating maps (ticket 34's 16) | 11 | 17 | 6,133 | 70 |
| Story rooms (the mod leaves them as the game draws them) | 16 | 18 | 109,293 | 106,536 |

- **Where:** the `bg021` sky ruins (`_01`, `_02`, `_03`, `_04`, `_06`, `_99`: 40 to 123 tiles each; lattice and whole transparent blocks mid-wall). Hairlines of sky along the `bg016` and `bg015` walls (a wrapped earth tile with a transparent texel row). House backs on `bg000_50` (17 tiles). `bg112_01` and `bg127_01` (under a tile each).
- **Why:** the tile is borrowed, not mirrored: earth (`wrap_plain`), a re-sourced misfit, or a fill with no face behind it. Some of those tiles are fringe tiles, or tiles the atlas leaves transparent under a fringe.
- **Floating maps:** round 3's rule (in round 8, accepted) already keeps see-through tiles to a wall's lowest row; 70 sky pixels are left.
- **The Golyat gable "holes"** found on the way are not holes: ticket 33's boards mirror stock gable triangles that are themselves fully cut out.
- **With the user's painted tiles** (`mod/edits`, as `make install` exports them): 265 tiles of holes on the ground battle maps, 160,689 sky pixels.

## The fix (2026-12-07, agent)

In `mod/src/hidden_sides.c`, on a map that stands on the ground (round 8's floating maps are left as they are):

- Each piece of new wall is checked after it is built (`piece_holes`): a point of a grid in each triangle that is cut out is a hole where the game's face behind the wall (`face_behind`: `side_at`, or a rounded corner pointing +a) is not cut out at the same point, or where there is none, except in the lowest piece of a span (a wall's foot, where a fringe may hang).
- A piece with holes is built again with the tile pickers (`nearest_side`, `matching_side`, `wrap_plain`) taking only tiles with no cut-out texel at all (`solid_only`), chosen as before among those. If that finds nothing, or still has holes, the first build stands. `hs_stats.seethrough` counts the pieces rebuilt; `hstest` prints it, and the mod's log says it per map.
- It needs the cut-out mask, which the mod can't read in the game. So `meshes.py export` (run by `make install` and `tools/package.sh`) now writes a mask for every mesh where it changes the generator's output: floating, or with pieces rebuilt. That is asked of the generator itself on each mesh with its own mask, and cached by the generator's source hash in `analysis/editor/cache/cutout.json`. No per-map step. 56 masks (15 floating, 41 ground meshes), 256 KB each, 14 MB.
- Without a mask, and on every piece with no hole, the output is unchanged byte for byte.

Why not on floating maps: with the rule there too, ticket 34's checker counted 47 more pixels of wall behind rounded corners on `bg111_05` (fins), for 17 small tiles of holes. Ticket 34 is accepted, so they keep round 8 byte for byte.

### Checks

- **After** (`census/new.tsv`, `census-table.tsv`):

  | Maps | Maps with holes | Tiles of holes | Hole pixels | Of them sky |
  |---|---|---|---|---|
  | Battle maps on the ground | 34 → 18 | 422 → 10 | 423,648 → 8,512 | 278,751 → 7,037 |
  | Floating maps | 11 → 11 | 17 → 17 | 6,133 → 6,133 | 70 → 70 |

  - `bg016`, `bg015`, `bg000_50`, `bg112_01`, `bg127_01`: 0. The `bg021` maps keep 0.6 to 1.9 tiles each (661 to 2,455 px); `bg016_03` and `bg016_05` keep 15 px each. 12 other maps keep a few points each, as today (8 to 109 px: `bg008_01`/`02`/`04`, `bg011_99`, `bg012_99`, `bg105_03`/`04`/`05`, `bg302_06`): the generator's grid doesn't see them.
  - Fringes at a wall's foot ("end"): 164,571 → 154,978 px. Mirrored see-through (windows, arches, fringes behind): 1,657,945 → 1,475,921 px, mostly on `bg021`, where a rebuilt piece covers the far side's fringe it used to mirror.
- **With the user's painted tiles:** 265 → 35 tiles of holes, 160,689 → 43,346 sky px. The rest are tiles the user painted that are see-through: `bg021_03` (16.9 tiles), `bg021_01` (6.6), `bg021_04` (4.0), `bg016_15` (1.8), `bg016_01` and `bg016_07` (0.5 each). Painted tiles always win, so the mod leaves them; the editor now shows them (below). The painted tiles apply as before on all 25 changed maps that have some (`applied` and `missed` the same).
- **Which files change:** 54 of 394 map files (49 battle-map files on 41 meshes, and 5 story-room files the mod doesn't build). The other 340, all 16 floating maps among them, are byte for byte today's with their mask. All 394 are byte for byte today's without a mask.
- **0° is stock:** renders at 0° are pixel-identical on all 54 changed files (new faces are wound to face away, step 10 of `docs/hidden-sides-build.md`).
- **Ticket 34's checker** on the 16 floating maps: every number the same as round 8 (the outputs are byte-identical).
- **Sanitisers:** `hstest` built with ASan and UBSan on the 54 changed files: no error, same output.
- **Speed:** a ground map with no mask costs nothing more (the check needs the mask). With one, `bg021_06` takes 135 ms instead of 35 ms offline, on the worker thread; Almorica gets no mask.
- **Masks shared by variants:** 3 meshes have variants whose atlas cuts out other texels (`bg000_0C_c2_t15`, `bg300_54_c0_t00`, `bg300_56_c0_t20`). Each builds the same faces with the first file's mask as with its own.

### In the game

- **How:** save 001 is in Chapter I. `bg021_01_c0_t00.dat` was copied over Almorica's `bg003_01_c0_t00.dat` and `_t20.dat` for two sessions, then restored; hashes match `analysis/ticket46/game/bg-before.sha256`. The save folder was backed up (`game/save-backup/`) and its hashes match `game/saves-before.sha256` at the end. Load lists with 001 highlighted: `analysis/harness/t46-list-before.png`, `t46-list-after.png`. Muted.
- **Before:** the mod built without `bg021_01`'s mask, which gives today's faces (8,523 new vertices, as offline). **After:** with it (8,484, and the log line "174 wall pieces took a solid tile in place of a see-through one", as offline).
- Same scene, same camera, Quarter Turns with `T`: `analysis/harness/t46-A-{000,090,180,270}.png` (before), `t46-B-*` (after); stacked in `analysis/ticket46/game/pair-*.jpg`. At 180°, the wall left of Denam shows the sky through a fringe halfway up before and is solid after (`game/crop-180.png`). Differences at 0° are sprites and the help ticker only (`game/diff-000.png`).
- Logs: `game/mod-before.log`, `game/mod-after.log`.

### The editor

- **It did not show the holes.** Its shader drew every texel opaque, so a cut-out texel showed its colour, mostly black (on the game's own fringes too). Now it discards texels with alpha under one half (`tools/editor/editor.js`), as the game cuts them out. Shots of `bg021_03` at 180°, old shader against new: `analysis/ticket46/editor/crop-bg021_03-180.png` (walls drawn black down to the floor before; fringes and the painted see-through tiles open after).
- It builds with each file's own mask, so it shows what the mod draws: on `bg021_01`, 8,484 new vertices and 174 pieces rebuilt, as in the game (`editor/after-*`).

### Found on the way

- **The `bg021` sky ruins are floating islands that ticket 34's test calls ground** (`bg021_01` to `_04`, `_06`, `_99`; only `bg021_05`'s mesh floats). Their new walls go down to the map's lowest point instead of ending under each column as the game's own sides do. Before this fix, the transparent tiles hid that, as holes; after it, those walls show as long curtains under the island at 180° (`page/img/bg021_*`). Giving them ticket 34's base is its own ticket.

### For the review

- Preview page: https://claude.ai/artifact/Thymq7CTzFiFYrMT6F2jk3 (what is tested, the numbers, the game and editor pictures, 8 maps before and after with yellow sky, every map with holes). Its files: `analysis/ticket46/page/`.
- In the editor: open `bg021_01`, `bg016_02` or `bg000_50` and turn to 180° (270° for `bg000_50`); the new walls have no holes. `bg021_03` shows the see-through tiles you painted, now visible.
- In the game: after `make install`, a changed map shows it at a turned view. None is reachable from save 001 (Almorica doesn't change); the test here swapped `bg021_01` in for Almorica, as ticket 34 did.
- Work files: `analysis/ticket46/` (tools in `tools/`, census tool `src/cut46.c`, census `census/`, `census-table.tsv`, game files `game/`, editor shots `editor/`).

## Comments

- 2026-12-07, agent: census done, fix built for ground maps (floating maps left as accepted in 34), the mask now exported for every mesh it changes, the editor cuts out see-through texels. Tested in the game on `bg021_01` swapped in for Almorica. Waiting for the user's review; the `bg021` curtains are a question for a new ticket.
- 2026-12-07, the user, on the review: "For 46, If the issue is really the crumbling sky tiles, then don't care about it, because I can simply paint them to be something else. That being said, in the ticket for BG000_50_C0_T00, the before and after still have clear holes in the middle of the map. I mean, you can check it easily. You can see that the bright yellow that appears outside the map is still found within the map. That should be a good enough indicator whether or not you accomplished your task."
  - Dispatcher, checking `analysis/ticket46/page/img/bg000_50_c0_t00-270-{before,after}.jpg`: the after still has three yellow holes in the backs of the houses in the middle of the map (around the two roofs left of centre and the one below them). Round 1 measured only sky through see-through texels of new walls, so it called this map fixed.
  - Round 2's task, in the user's terms: **no yellow (sky) inside the map's outline** at 90°, 180°, 270°, on every battle map. That is the measure, whatever the cause. The see-through fringe tiles are not a concern any more (the user repaints them); round 1's change stays as it is.
