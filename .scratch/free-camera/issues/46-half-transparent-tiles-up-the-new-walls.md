# 46: Half-transparent tiles higher up the new walls

**What to build:** A new wall shows no cut-out (half-transparent) tile except where the game's own fringe would: no lattice of holes part-way up a wall.

Found by the agent on ticket 34's round 3 (2026-12-06). Written as its own ticket because the fix changes which tile every new wall takes, on ground maps too.

**Blocked by:** 34 (dispatcher, 2026-12-06: both change which faces and tiles the generator builds)

**Status:** done (2026-12-07), accepted by the user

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

## Round 2 (2026-12-07)

The measure is the user's: **no yellow (sky) inside the map's outline** at 90°, 180° and 270°. Offline only, because ticket 48 holds the game lane and `mod/src/hidden_sides.c`. The generator change is in a copy, `analysis/ticket46/r2/src/hidden_sides.c`, with its diff against HEAD in `analysis/ticket46/r2/hidden_sides.diff`. It is to be ported after ticket 48.

### The census

- **Tool:** `analysis/ticket46/r2/src/sky46.c`. It renders the game's mesh with the mod's new faces, as `cut46` draws them: cut-out texels see-through, the sky yellow. Every patch of sky the map surrounds is a *hole*. Holes under 4 px are counted apart ("small").
- **Cause:** each hole goes to what the ray from the camera first meets inside the map's solid. The solid is the column under each top: from the highest top that isn't cut out, down to the mesh's lowest point. It goes by most of the hole's pixels:
  - **ours**: the ray goes in through a turned view's side (−x or −z) that the mod should have built. Ours to fix.
  - **front**: through a +x or +z side the game never built, because 0° can't see it.
  - **seethru**: through a cut-out texel of a new face's tile.
  - **game**: through a face of the game's that 0° also sees, or through a top. The game's own cut-out texels.
  - **cutout**: through a top the atlas cuts out.
  - **open**: the ray meets no solid at all: no floor.
  - **edge**: a hairline through a cut-out texel within 1/16 cell of a game face's edge.
- **Sample:** every battle map, one file per mesh (`r2/battle.txt`: 243 ground meshes, 15 floating), at each turned view.
- **Check at 0°:** each map is also rendered at 0° in the same frame, with and without the new faces, and the pixels that differ are counted ("changed").

### Before and after

Ground battle maps, turned views summed, holes of 4 px or more (holes / pixels):

| Cause | Before (HEAD) | After |
|---|---|---|
| ours | 160 / 24,044 | **43 / 897** |
| game | 138 / 10,048 | 129 / 3,675 |
| front | 15 / 4,638 | 17 / 4,646 |
| seethru | 218 / 36,390 | 216 / 36,042 |
| cutout | 4 / 45 | 4 / 45 |
| open | 86 / 275,139 | 86 / 275,139 |
| edge (hairlines) | 24,599 / 333,465 | 24,482 / 328,494 |
| pixels changed at 0° | 0 | 0 |

- **Floating maps:** every number the same (ours 7 / 2,986, front 2 / 427). Their files are byte for byte today's.
- **`bg000_50`:** ours goes from 6 holes / 4,213 px to 0 at 90°, and from 7 / 3,349 to 0 at 270°. The three holes in the house backs are closed.

### Why the holes were there

There were two cases, both on maps that stand on the ground. In both, the generator stopped a wall's foot at the neighbour's top across the plane (`L`), and a turned view looks past that top.

- **An invisible top over nothing.** The town maps paint a house's roof on flat tops. They leave the cell beside a house as a top the atlas cuts out whole (a "lid"), sometimes over nothing (`bg000_50`, `bg000_0A` to `_10`, `bg000_52`, `bg300_5x`). The wall stopped at the lid, and the lid shows the sky.
- **A top over a lower one, across a cell line.** Examples: a castle's parapet, painted as a see-through wedge on a top over the walk one step below (`bg003_01`, `bg004` to `bg008`); a tower's square top over the game's rounded corner (`bg014_*`, `bg105_*`). The wall stopped at the upper top, and a turned view sees under it, between the two.

### The fix (`open_foot`)

It is in `do_plane`, where `eave_foot` doesn't apply, on ground maps with the cut-out mask only (`c->lid`, set in `hs_build_full` when `c.alpha && !c.floats`). It picks the foot of a sample of new wall:

- **Lid case.** The top across the plane is a lid (`is_lid`: 9/10 of a 17×17 grid of points in it are cut-out texels), and there is no top under it that isn't one (`top_seen`). Then the foot goes to the ground, with two exceptions:
  - a chimney's mouth (a lid under 0.45 cell wide), which the roof hides;
  - a lid past the map's edge (an eave over the outside, `bg000_0C`). The map must go on beyond it: a top that isn't a lid within three cells further across.
- **Two-tops case.** It applies only on a whole cell line, outside ticket 25's partial cells. Under the top across, another top lies half a step or more below `min(U, L)`. Then the foot goes down to that lower top, if either:
  - a top over that cell, as high as `min(U, L)`, has a cut-out texel (`cell_seethru`), or
  - the game has a rounded corner (an off-axis side, `round_under`) within a cell, standing between the two.
- **Elsewhere:** the foot stays `L`, as before. That covers a house's flat top under its roof slopes: no cut texel, no corner.
- **Count:** `hs_stats.opened` counts the samples moved.

### Checks

- **0° is stock:** no pixel changes at 0° on any battle map (sky46's same-frame count).
- **Floating maps (ticket 34's 16):** byte for byte today's, so ticket 34's checker numbers are unchanged.
- **Which files change:** of all 394 map files, 79 change with their own mask; with no mask, none (the change needs the mask). The 79 are:
  - 55 battle meshes' first files and 13 variants;
  - 11 files the mod doesn't build as battles (the `_99` debug maps, `bg000_07`, the `bg202`, `bg205` and `bg214` story rooms).
- **Bytes change, pixels don't:** only `bg014_10` (4 hidden triangles).
- **Nothing got worse:** every changed battle map was looked at before and after, at the view that changes. The new faces stick out past the map's outline only on `bg021_02` at 270° (175 px, the sky ruins of ticket 50). A first version put house walls down to the ground in front of the outer cliff on 10 town maps (lids over the map's edge). The rule that the map goes on past the lid removed that.
- **Hole counts that grow:** a few by a handful of pixels where a big hole closed and a sliver of it now reads as another cause:
  - `bg014_01` game +7 px;
  - `bg105_01` and `bg105_04` front +4 px each;
  - `bg014_07` edge +6 px, `bg021_06` edge +29 px.
- **Painted tiles:** `applied` and `missed` are the same before and after on all 51 changed files that have painted tiles (`mod/edits`, read only).
- **Variants:** 66 variant files build the same with their mesh's first file's mask as with their own.
- **Sanitisers:** ASan and UBSan on the 79 changed files report no error, with output the same as the normal build.
- **Speed:** offline, `bg000_50` takes 102 ms (56 ms before), `bg021_06` 136 ms (131), `bg105_05` 41 ms (37). This runs on the worker thread.

### Porting it into the mod (after ticket 48)

- **The patch:** `analysis/ticket46/r2/hidden_sides.diff` applies to HEAD (`git apply --check --cached`). It adds:
  - `is_lid`, `top_seen`, `round_under`, `cell_seethru`, `open_foot`;
  - three ctx fields (`round`/`nround`, `holed`, `lid`), set up in `hs_build_full` and freed in cleanup;
  - the call in `do_plane`;
  - `hs_stats.opened` in `hidden_sides.h`;
  - `opened %d` in `tools/hstest/hstest.c`'s line.
  
  No getenv, no debug output.
- **`tools/editor/meshes.py`:** `_mask_one` must also read ` opened (\d+)` and count it with `seethrough`, so the mask ships for every mesh it changes. That is 43 more battle meshes than round 1, 55 changed battle meshes in all. Masks are 256 KB each.
- **Mod log:** the per-map log line could add "N wall samples opened".

### What's left, and why

- **ours, 897 px over 43 holes:**
  - Notches of 20 to 76 px a map, where a top's own cut-out corner sits on its edge: `bg150_01`, `bg005_02`, `bg013_02`, `bg165_03`, the `bg014` towers.
  - 285 px on the `bg021` sky ruins (ticket 50).
  
  Closing them means walls under tiles the game cuts out on purpose. The rule tried for that (any cut-out texel at an inset point) changed 140 files: grass tiles have ragged borders, and the `bg021` curtains got worse. So it was dropped.
- **front, 4,646 px:** faces the game never built, because 0° can't see them. These are the arcade on `bg112_01` (1,108 px) and the `bg021` ruins (3,530 px, ticket 50). Closing them needs turned-only front faces on ground maps, which only the floating maps have (ticket 34).
- **open, 275,139 px:** the ray meets nothing, not even a wall: courtyards and pits with no floor in the game's mesh.
  - Walls can't close them; only a floor can, which the generator doesn't build.
  - On 19 of the 24 maps the unmodded game shows such holes at 0° too, so ticket 36 applies. On some of them the turned views show more of the holes (`bg018_17`, `bg105_03`, `bg020_17`).
  - On five maps a wall hides them at 0°: `bg105_05` (16,506 px), `bg020_02` and `bg320_50` (1,189 each), `bg112_01` (103) and `bg018_18` (31). See the question below.
- **seethru, 36,042 px:** mostly the `bg021` crumbling tiles (32,427 px on `bg021_04` and `_06`), which the user repaints.
- **game, 3,675 px, and edge, 328,494 px:** the game's own cut-out texels, which show at 0° in stock too. The hairlines are one or two texels along a tile's UV diagonal (`analysis/harness/t46-B-180.png`, in the game, shows none at that size).

### Question for the user

Ticket 36's rule leaves the holes where the game has no geometry and that show at 0°. The five maps above show theirs only when turned. The biggest is a pit with no floor on `bg105_05` (bottom right at 270° on the page). Should the generator lay a floor there? That is a new kind of face (a top), so a new ticket. Or does ticket 36's rule cover them too?

### For the review

- **Preview page:** https://claude.ai/artifact/SjykKcDGwa9YxVPCbNXY8j. It has:
  - what is tested, with the sky yellow;
  - `bg000_50` at 270° first;
  - the numbers;
  - what's left;
  - every map whose holes change, before and after (65 views, with zooms where the change is small);
  - the five maps whose walls change with no hole change.
  
  The renders include the user's painted tiles. Its files are in `analysis/ticket46/r2/page/`.
- **Work files:** `analysis/ticket46/r2/`:
  - `src/` holds the generator copy, HEAD's copy in `src/head/`, and `sky46.c`;
  - `tools/` holds `run.sh`, `gen.sh`, `census.sh`, `sum.py`, `all394.sh`, `outline.sh`, `page.sh` and `pagehtml.py`;
  - `census/head` and `census/r2` hold the census per map;
  - `tmp/sum-head-r2.txt` has the totals and the per-map changes.

## Round 2 ported into the mod (2026-12-07)

### What changed

- **The diff, merged by hand.** `r2/hidden_sides.diff` no longer applied to HEAD (tickets 48 and 50 had changed `hidden_sides.c` and `hstest.c`). It was merged three ways with `git merge-file` (base `r2/src/head/`, which is `a40b1e5`; theirs `r2/src/`; ours HEAD). Two conflicts, both "keep both sides":
  - the end of `ctx`: ticket 48's fields (`edits` … `base_cells`) and round 2's (`round`/`nround`, `holed`, `lid`), one after the other;
  - the cleanup in `hs_build_full`: round 2's `free(c.lid), free(c.round), free(c.holed)` on the `slant` line, and ticket 48's `free(c.cut_used) …` line kept below it.
  
  The ported change is round 2's own, line for line: the diff of HEAD to the port and of `r2/src/head` to `r2/src`, without line numbers, are identical. `hidden_sides.h` (`hs_stats.opened`) and `hstest.c` (`opened %d`) merged with no conflict.
- **Beyond the diff:**
  - `tools/editor/meshes.py` `_mask_one` reads ` opened (\d+)` (and fails if it's missing, as for `seethrough`) and returns `seethrough + opened`, so a mesh gets its mask where either is non-zero. Docstrings say so.
  - `mod/src/hidden_sides_hook.c`: the log line the ticket suggested, "N wall samples opened: their foot goes down past an invisible top or an overhang (ticket 46, round 2, cutout-….bin)", when `opened` is non-zero.
  - `docs/hidden-sides-build.md`: step 14, `open_foot`.
  - Nothing else. No getenv, no debug output.
- **Ticket 50 and the fix.** `open_foot` runs only where `c.alpha && !c.floats`, and `c.floats` is set by `build_bottoms` before it, so ticket 50's `bg021` sky ruins, now floating, never take it.

### Checks (offline)

Work folder `analysis/ticket46/port/`. `build.sh` builds `build/hstest` from the working tree (`mod/src`, `tools/hstest`), `build/hstest.head` from `git show HEAD:` copies (`src/head/`), and round 2's `sky46`. Round 2's tools are copied into `tools/` unchanged (`gen.sh`, `census.sh`, `sum.py`, `pixdiff.sh`, `ppmdiff.py`, `all394.sh`); `explain.py`, `edits.sh`, `render.sh` and `gameimg.py` are new.

- **The census, against round 2's.** Ground battle maps, turned views summed, holes of 4 px or more (holes / px), `tmp/sum-head-port.txt` and `tmp/explain.txt`:

  | Cause | r2: before | r2: after | Port: before (HEAD) | Port: after |
  |---|---|---|---|---|
  | ours | 160 / 24,044 | 43 / 897 | 150 / 23,503 | **34 / 591** |
  | front | 15 / 4,638 | 17 / 4,646 | 9 / 1,108 | 11 / 1,116 |
  | seethru | 218 / 36,390 | 216 / 36,042 | 15 / 328 | 14 / 260 |
  | game | 138 / 10,048 | 129 / 3,675 | 104 / 8,362 | 95 / 1,989 |
  | cutout | 4 / 45 | 4 / 45 | 3 / 17 | 3 / 17 |
  | open | 86 / 275,139 | 86 / 275,139 | 86 / 275,139 | 86 / 275,139 |
  | edge | 24,599 / 333,465 | 24,482 / 328,494 | 23,861 / 321,733 | 23,745 / 316,751 |
  | changed at 0° | 0 | 0 | 0 | 0 |

  - **The difference is ticket 50's, all of it.** Ticket 50 made five battle meshes floating (`bg021_01`, `_02`, `_03`, `_04_c3`, `_06`), so they leave the ground rows. Without those five, round 2's before and after are the port's before and after, every cause, number for number (ours 150 / 23,503 → 34 / 591). Round 2 had them at ours 10 / 541 → 9 / 306 (and front 3,530 px, seethru about 36,000 px). On the port they are floating maps and byte for byte HEAD's.
  - **Bytes:** the other 253 battle meshes build byte for byte as round 2's copy. HEAD's and round 2's HEAD differ on the same five maps only. Ticket 48 changes nothing here (its cuts need an edits file; `gen.sh` passes none).
  - **Floating rows:** before = after (ours 9 / 3,229, front 2 / 427), the five ruins included.
  - **`bg000_50`:** ours 6 / 4,213 → 0 at 90°, 7 / 3,349 → 0 at 270°, as round 2.
- **Which files change** (`tools/all394.sh`, `tmp/all394.txt`): with their own mask, 73 of the 394 map files; without a mask, none. Round 2 had 79; the 6 gone are `bg021_01`, `_02`, `_03`, `_04`, `_06` and `_99`, floating since ticket 50. No file that differs is floating.
- **0° is stock:** `tools/pixdiff.sh head port` (`tmp/pixdiff-head-port.txt`): 0 px at 0° on every battle map; sky46's same-frame count is 0 too.
- **Floating maps** (ticket 34's 16 and ticket 50's `bg021` ruins): byte for byte HEAD's, with and without the mask.
- **Ticket 48's cuts and the painted tiles** (`tools/edits.sh`, `tmp/edits.txt`): every one of the 237 edits files `meshes.py export` writes, on its map file, HEAD against the port, with and without the mask. `edits`, `applied`, `missed` and `cuts` are the same on all 237 both ways. Bytes: without the mask all 237 the same; with it, 48 differ (maps the fix changes), 189 the same. `bg111_10` (`mod/edits/bg111_10_c0_t00.txt`, 40 `base` lines): "edits 41 applied 41 missed 0 cuts 40", byte for byte HEAD's. `meshes.py check` passes.
- **`mod/edits/`** was only read. Its hashes are the same before and after (`game/edits-before.sha256`).
- **Masks shipped:** `meshes.py export` now writes 105 masks (`tmp/mask-meshes-why.txt`), up from 56:
  - 21 floating meshes;
  - 35 with pieces rebuilt (round 1);
  - 49 new, with samples opened: **43 battle meshes**, as the ticket said, and 6 the mod doesn't play as battles (`bg000_07`, `bg003_99` to `bg007_99`).
  
  About 26 MB in all, 256 KB each.
- **Sanitizers** (`SAN=1 ./build.sh`): ASan and UBSan on the 73 changed files, no error, output the same as the normal build.

### In the game (one session before, one after)

- **Setup:**
  - Backed up first: the save folder, Almorica's two map files, the game's log and settings file (`game/save-backup`, `bg-backup`, `saves-before.sha256`, `bg-before.sha256`, `log-before.log`, `ini-before.ini`).
  - `bg000_50_c0_t00.dat` copied over `bg003_01_c0_t00.dat` and `_t20.dat`, and `export/` (made by `meshes.py export` from the user's `mod/edits/` with the port's generator, as `make install` does) installed as `tor-free-camera-edits/`. Muted.
  - **Before:** ticket 53's DLL (`build/dinput8-head.dll`, sha256 `dc92de6b…`, code as HEAD). **After:** the port's (`build/dinput8.dll`, sha256 `af960411…`).
- **Load lists with 001 highlighted:** `analysis/harness/t46p-list-before.png`, `t46p-list-after.png`.
- **Logs** (`game/mod-before.log`, `game/mod-after.log`):
  - Before: 12,492 new vertices, "31 wall pieces took a solid tile".
  - After: 33,516 new vertices, 238 pieces, "334 wall samples opened".
  - Both: "304 painted tiles and 0 cuts of the base applied, 0 found no new face".
  - The same counts as `hstest` offline with the mask and the export's edits file.
- **Shots:** same scene and camera (Denam's first turn, the game's farthest zoom), Quarter Turns with R. Full size: `analysis/harness/t46p-A-{000,090,180,270}-far.png` (before), `t46p-B-*` (after), and `t46p-A-090.png`/`t46p-B-090.png` at the default zoom. JPEG copies and crops: `analysis/ticket46/port/page/img/game-*.jpg`.
  - **270°:** before, the green fog shows through the backs of the two houses left of centre and the one below them (`game-270-crop-before.jpg`). After, they are closed (`game-270-crop-after.jpg`).
  - **90°:** before, fog through several house backs and gables (`game-090-crop-before.jpg`); after, none (`game-090-crop-after.jpg`).
  - **0°:** before against after, the pixels that differ are sprites, the cursor, the AT marker and the help ticker only (`game/diff-000.png`).
- **Afterwards:**
  - The game is stopped; `dinput8.dll` and `tor-free-camera-edits/` are removed.
  - Almorica's files are restored (hashes match `bg-before.sha256`), and the saves' hashes are unchanged.
  - The game's log is put back; `tor-free-camera.ini` is unchanged.

### For the review

- **Preview page:** https://claude.ai/artifact/4RVE17mj7t8DbqnuRXAcxK. It has what is tested, `bg000_50` at 270° and 90° offline (yellow sky) and in the game before and after, and the census numbers. Its files: `analysis/ticket46/port/page/`.
- **Offline pictures:** `analysis/ticket46/port/page/img/bg000_50_c0_t00-{90,270}-{before,after}.jpg` (identical to round 2's, since the bytes are).
- **In the game:** after `make install`, `bg000_50` isn't reachable from save 001 (Almorica doesn't change). The 50 battle meshes the fix changes are listed in `analysis/ticket46/port/tmp/all394.txt` (with the other files it changes).

## Comments

- 2026-12-07, agent: census done, fix built for ground maps (floating maps left as accepted in 34), the mask now exported for every mesh it changes, the editor cuts out see-through texels. Tested in the game on `bg021_01` swapped in for Almorica. Waiting for the user's review; the `bg021` curtains are a question for a new ticket.
- 2026-12-07, the user, on the review: "For 46, If the issue is really the crumbling sky tiles, then don't care about it, because I can simply paint them to be something else. That being said, in the ticket for BG000_50_C0_T00, the before and after still have clear holes in the middle of the map. I mean, you can check it easily. You can see that the bright yellow that appears outside the map is still found within the map. That should be a good enough indicator whether or not you accomplished your task."
  - Dispatcher, checking `analysis/ticket46/page/img/bg000_50_c0_t00-270-{before,after}.jpg`: the after still has three yellow holes in the backs of the houses in the middle of the map (around the two roofs left of centre and the one below them). Round 1 measured only sky through see-through texels of new walls, so it called this map fixed.
  - Round 2's task, in the user's terms: **no yellow (sky) inside the map's outline** at 90°, 180°, 270°, on every battle map. That is the measure, whatever the cause. The see-through fringe tiles are not a concern any more (the user repaints them); round 1's change stays as it is.
- 2026-12-07, agent, round 2: census of sky inside the map, by cause, over all battle maps. Fix offline in a generator copy (`open_foot`: walls go down past invisible tops and past tops over a lower one where a turned view sees between them), ground maps with the mask only. The mod's own missing walls go from 24,044 to 897 px; `bg000_50`'s holes are closed. 0° and the floating maps are unchanged. Preview: https://claude.ai/artifact/SjykKcDGwa9YxVPCbNXY8j. Waiting to be ported after ticket 48. A question for the user: floors for the five maps whose no-floor holes show only when turned (`bg105_05` and others).
- 2026-12-07, the user, after the explainer page (https://claude.ai/artifact/KZoQPAAYUU4sYYAdxecbsT) on floors for the five no-floor spots: "no leave 46. if it has a gap, it's by design. leave all, consider it done." No floors; every remaining gap is by design. Round 2 (already being ported into the mod when the user answered) is finished by that port; nothing more is built on 46.
- 2026-12-07, agent, port: round 2's `open_foot` is in the mod (merged by hand on top of tickets 48 and 50; beyond the diff only `meshes.py` counting `opened`, a log line and step 14 in `docs/hidden-sides-build.md`). Ours goes from 150 / 23,503 to 34 / 591 on the ground battle maps; round 2's 160 / 24,044 to 43 / 897 less the five `bg021` ruins, which ticket 50 made floating. 0°, the floating maps, ticket 48's cuts and the painted tiles are unchanged. In the game on `bg000_50` swapped in for Almorica, the house backs are closed at 90° and 270°. Preview: https://claude.ai/artifact/4RVE17mj7t8DbqnuRXAcxK. Status left as the dispatcher set it after the user's word ("consider it done").
