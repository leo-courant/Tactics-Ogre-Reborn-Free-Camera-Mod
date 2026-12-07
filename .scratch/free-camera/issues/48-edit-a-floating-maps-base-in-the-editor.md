# 48: Edit a floating map's base by hand in the editor

**What to build:** In the editor (`make editor`), the user can delete chosen blocks of a floating map's base, per map, for looks. The base ticket 34 builds stays the working default; after a deletion the map is still closed (no sky slots, no bare faces), and the mod draws it the same way.

Asked by the user, 2026-12-07, accepting ticket 34's round 8 (a flat base per island, much deeper than before): "we will go with that depth for now, maybe later we can look at editing it ourselves in the make editor, to remove blocks etc".

**Blocked by:** none (34 accepted 2026-12-07)

**Status:** done (2026-12-07), accepted by the user

## Notes

- Ticket 34's round 8 makes every block of an island reach the island's deepest underside. Tall parts look like solid blocks; on 2026-11-29 the user had wanted floating maps to stay "slim and slick".
- Today the editor paints tiles but can't change geometry, and the front faces ticket 34 adds aren't paintable there (see ticket 34).
- Must not touch the user's existing `mod/edits/` files; whatever format holds base edits has to sit beside them.

## The user's request (2026-12-07)

"add a ticket for the editor to delete certain blocks such that the basis of it is functional. and then i can delete the blocks for artistic reasons. for example attached map image looks so much better with that floating bridge."

- The picture, `analysis/ticket48/user-bg111_10-card.png`: the editor's card for `bg111_10_c0_t00`, where a long thin bridge crosses the map with sky under it. With round 8 the bridge's island gets a flat base down to the deepest point; the user wants to be able to delete the blocks under it so it floats again.
- Dispatcher's reading: "the basis is functional" = the generated base is the default and always closed; the user's deletions are on top of it, and whatever a deletion exposes gets its faces, so nothing opens to the sky. The checks of ticket 34 (holes, slits, bare faces, single triangles, flat bottom per remaining run) still pass after a deletion, except where the user deliberately made a gap.

## Acceptance

- [x] In the editor, a tool selects blocks of the base (a column below a cell, or a range of steps) and deletes them; undo/redo; saved per map beside the painted tiles, without rewriting the user's existing `mod/edits/` files' content (a new line kind or a new file; the agent says which and why)
- [x] After a deletion, the faces around the gap are built, textured like their neighbours, and paintable
- [x] The mod reads the deletions and draws the same as the editor (checked offline with `tools/hstest` and once in the game)
- [x] Maps without deletions come out byte for byte as today
- [x] `bg111_10`'s bridge shown floating, as a worked example, in a preview (the user decides whether to keep it; the agent does not save it into `mod/edits/`)
- [x] `tools/editor/README.md` says how to use it

## Work log (agent, 2026-12-07)

Work files: `analysis/ticket48/` (`build/hstest` new generator, `build/hstest.head` from HEAD, `build/check` ticket 34's round 8 checker with cuts, `tools/`, `tmp/`).

### Design

- **What a block is.** The base under one cell (a 1x1 world-unit column), from the generator's underside up. A deletion raises that cell's underside to a chosen height step. It can go up to the least thickness the generator keeps under a top (`whole_below(top - min(typ, 1))`, the same floor round 8 uses), never above, and never lowers anything: the top tiles and the game's own sides stay. "A range of steps" is the depth you raise it to; a column is the cell. Cutting from the bottom only (not a slot in the middle) keeps every block one closed box and every gap open to the sky below, which is what a floating map looks like.
- **How it is stored: a new line kind in the same edits file**, `base X Z K` (cell corner in world units, step K where the block now ends). Why not a new file: the mod, `make install`, the editor's export/merge and the mesh-key matching already work per edits file, so a cut travels with the painted tiles of its map and its mesh line with no new plumbing; old files have no `base` lines, so they read and come out as before, and saving appends lines without rewriting the user's existing ones (the editor writes the whole file the same way it does today: same lines, same order, cuts after the tiles).
- **How the exposed faces are built.** The cut is applied to the generator's per-cell underside (`bot`) right after round 8's flat base and before anything reads it, so the walls (-x, -z), the front faces (+x, +z), the lids, the game-triangle hiding and the backings all come from the same code as everywhere else. A cut cell's +x/+z neighbour behind it fills the window the game leaves in its side (a fix found by the checker: without it 3,194 px of a side were bare at 180°).
- **Textured like the neighbours, and paintable.** The new faces take their tiles the way every generated face does (the nearest riser above, the same see-through check). Front faces (+x, +z) are now paintable tiles too, named `+x`/`+z` in the edits file (the `-x`/`-z` lines are unchanged).

### Checks so far (bg111_10, the bridge, each block of the bridge cut as thin as allowed: 40 `base` lines)

- No cuts: byte-identical to HEAD (new triangles, colour sources, hidden list, both views).
- Default View (0°): 0 pixels change (round 8's checker, plain render).
- Each block's four sides closed (`analysis/ticket48/tools/sides.py`, sampled 8 per cell, 8 per step, against kept game triangles plus new faces): the cut cells and their neighbours, 26,432 samples, 0 open, 0 faces hanging below an underside (before the cut: 49,184 samples, 0 open). Elsewhere on the map 2,656 open samples, the same before and after (round 8's own, not this ticket's).
- Round 8's checker (`analysis/ticket48/build/check`, its r8 checker with `CUTS=`: an island's runs split where the cut differs, a side under a neighbour cut higher counts as open from that underside down; without `CUTS` it gives the r8 checker's numbers), frame of the uncut map, before → after: 90° and 180° identical (the bridge is behind the back wall there); 270°: holes 0 → 6,804 and gaps 0 → 3 (125 px) are the sky under the bridge, which is the point, plus one 7 px hairline at the corner of (20,5)'s wall, round 8's kind of hairline; bare 389 → 594 is the checker reading the game's +z fringe and the new -z wall at z=11 as one surface; stilts 885 px are the game's own pillar at x=9 under cells (8,7)/(8,8), left uncut. 0°: 0 px change; its bare/stilt counts rise because the checker's solid model now has the bridge thin while the game's own deep fringe hangs under it (the Default View draws the game whole, as ticket 34 decided). Missing sides 0; single triangles 22 → 14. Flat-bottom lines 4 → 35: the bridge is a stair (tops 22 down to 4) cut each cell to its own least thickness, so its underside steps with it on purpose; the rest are the checker's 1.05 reach reading the bridge's second row.

### Stress test (all 15 floating maps with a mask; bg206_01 has none in the cache)

`tools/cutall.sh`: each map cut twice, (a) every cell of the base as thin as allowed (164-449 cuts a map), (b) a random third of the cells to a random step, plus lines below the base, above the top, and off the map. Sanitizer build (ASan+UBSan): no error, every out-of-range line clamped or counted missed. `-O1` sanitizer and `-O2` builds give the same bytes. `tools/newopen.sh` then counts the block sides open with the cuts that were not open without them (`tools/sides.py`, as above). That found five faults, all fixed in `hidden_sides.c`, each only where a cut is:

1. A block at the map's lowest point got no wall under a cut neighbour (the under-span was only built above the ground): hundreds of sides on bg111_01/02/03/05/11/12, bg021, bg022.
2. A piece laid over a one-triangle tile (a rock point's tip) left the other half open: it now takes a whole tile for the rest, as round 8's front faces do (`r8_fill_rest`).
3. A cell whose top dips in part (a step inside the cell, bg021_05) could be cut above that lower top: the least thickness is now measured under the cell's lowest top (25 samples a cell).
4. Where a block's top doesn't reach its edge (a rock, bg022_01), its side under a cut neighbour was left open: it is closed from the underside up to the base's top for that cell.
5. Pieces behind the game's rounded corners (off-axis faces) were skipped, but beside a cut those faces are below the cut and hidden: the piece now stays beside a cut (walls and fronts).

After the fixes: every cut thin, 3 sides on 2 maps with a sliver open (6-8 samples, an eighth of a cell by one step, where a top meets the edge at a corner); random cuts, 0. All 398 maps with no cuts still byte-identical to HEAD (re-run after the fixes).

### Editor

- **Base tool (U)**, in the tool row. Click a top: that cell's block becomes as thin as it may be. Click a side (the game's or a new face) or an underside: the block ends just above the step clicked, so each click on the underside takes one more step. Drag: more cells at the same level (from a top: each as thin as it may be). Shift+click (or drag) gives blocks back. The yellow box under the pointer shows what a click takes away; cut blocks are outlined in pink at their new underside (with G). Undo/redo and Save as for tiles. On a map that doesn't float the tool says so and does nothing.
- **Front faces are paintable**: the eyedropper, brush, fill, eraser, select, copy and paste work on `+x`/`+z` tiles as on `-x`/`-z` ones (a tile now carries its facing; the mirror convention is per facing).
- `serve.py`'s preview returns the base table (`hstest -B`: per cell its top, the generator's underside, the least thickness and the cut). `meshes.py` accepts `+x`/`+z` and `base` lines (`EDIT_RE`); merging keys a base line by its cell; `check` counts cuts apart. The mod logs "N painted tiles and M cuts of the base applied".
- Tested headless on port 8766 against a copy of `mod/edits` (`analysis/ticket48/edits`), with the generator built under `analysis/ticket48/editor` (`tools/serve48.py`, `tools/meshes48.py`): the user's editor and its `analysis/editor/hstest` were not touched. `tools/edshot.py` cuts bg111_10's bridge with real pointer events: two drags along the bridge's rows and clicks on the rocks gave exactly the 40 planned `base` lines (6 tops hidden at 270° were clicked at 0°); undo/redo took the last stroke off and back; Shift+click gave a block back; a `+z` front tile under the bridge was picked and painted; Save wrote the copy's file with the user's lines first, unchanged, then `+z 9 10 16 side +z 9 10 17` and the 40 cuts. `meshes.py check` on the copy: "1 painted tiles and 40 cut blocks of the base applied on bg111_10_c0_t00", no problem.
- Repainting tiles with what the generator already shows is not pixel-identical, for `-x`/`-z` tiles (15,511 px at 270° on bg111_10) as for the new `+x`/`+z` ones (7,046 px at 90°): a painted tile is laid whole on its cell while the generator's pieces are clipped; this is ticket 19's behaviour, unchanged.
- `README.md`: a "Base tool" section, the `base X Z K` line and why it lives in the same file, `+x`/`+z` tile directions, and that cuts are applied before the tiles.

### In the game (one session, 2026-12-07)

- Save folder and the target map's files backed up first (`analysis/ticket48/game/save-backup`, `bg-backup`, sha256 lists). bg111_10's map file was copied over Almorica's (bg003_01 t00/t20) for the session, with the test DLL (`analysis/ticket48/build/dinput8.dll`) and the copy's export (`analysis/ticket48/game-edits/`) as `tor-free-camera-edits/`. Muted.
- Load list: save 001 highlighted (`analysis/harness/t48-list.png`).
- The mod's log: "1 painted tiles and 40 cuts of the base applied (ticket 48), 0 found no new face", 159,717 new vertices, 937 game triangles hidden; `hstest` on the same files gives the same counts.
- Shots at the four quarter turns: `analysis/harness/t48-on-000.png`, `-090`, `-180`, `-270` (grid: `analysis/ticket48/game/on-grid.jpg`). At 270° the bridge floats with Denam on it; it matches the offline render.
- Afterwards: game stopped; Almorica's files restored (hashes match the backup), saves' hashes unchanged, the DLL and `tor-free-camera-edits/` removed, the game's log put back. Test editor server (port 8766) stopped; the user's editor was not touched.

### Preview

Private artifact: https://claude.ai/artifact/4vNxfFRbZCirDa6PRLTWBY (local copy `analysis/ticket48/preview/index.html`): the tool in the editor (`ed-*.jpg`, full shots in `analysis/ticket48/shots/`), bg111_10 before/after at 0°, 90°, 180°, 270° with yellow sky (`b-*.jpg`, `t-*.jpg`), the checker's numbers, and the game shots (`game-*.jpg`).

### For the user

- The bridge's cuts are only in the test copy, `analysis/ticket48/edits/bg111_10_c0_t00.txt` (your lines, then one painted `+z` tile and 40 `base` lines). To keep the floating bridge, cut it yourself in the editor (U, two drags along the bridge's rows and a click on each rock), or copy those 41 lines to the end of your file.
- Left as is: on the stress test with every block cut as thin as allowed, 3 slivers stay open on 2 maps (bg021 and bg022, an eighth of a cell by one step each, where a top meets its edge at a corner). Random cuts open none. Not worth a ticket unless one shows when you paint.
- Note: `mod/edits/bg111_10_c0_t00.txt` carries your `holes` mark.

## History

- 2026-12-07: built by an agent (Opus 5.5): `base X Z K` lines, the Base tool (U), paintable front faces, checked offline (census of 398 maps, sides, round 8's checker, a stress test on 15 maps) and in the game. Awaiting the user's review.

## Comments

- 2026-12-07, the user, with the after picture of `bg111_10`: "well that's perfect for that ticket review  keep that map like in the after here such that i dont have to do the bridge edit myself". Accepted. The dispatcher appended the test copy's 41 lines (40 `base` cuts, 1 painted `+z` tile) to `mod/edits/bg111_10_c0_t00.txt` after checking the copy began with the user's file byte for byte; the user's 5 lines are unchanged (commit b115c88; their file before is kept in `analysis/ticket48/bg111_10-user-before.txt`).
