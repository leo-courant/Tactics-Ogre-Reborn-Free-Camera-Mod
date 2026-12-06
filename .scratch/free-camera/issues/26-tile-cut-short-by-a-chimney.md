# 26: A wall tile cut short by a chimney in front of the wall behind it

**What to build:** A new wall tile whose far side is only partly a face (a chimney, a dormer) is built whole: the rest takes the next face further back, or a whole tile when there is none.

Found by the user on 2026-11-28 in the editor, on `bg000_05_c0_t00` (30×30): a hole at the top of a house's wall at the map's −x edge, open to the sky with a post standing in it.

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## Cause

- Each new piece takes its texture from the nearest +a face behind its centre, and is cut along that face's triangles (steps 5 and 7 of `docs/hidden-sides-build.md`).
- At x = 0, cell z 17, step 16 on `bg000_05`, that face is a chimney's front at x = 2.375. It covers only part of the tile, and the rest of the tile was dropped. The "post" was the part the chimney covered.
- Behind part of the rest there is no side face at all: the house's back wall (x = 3) is a gable that slopes away below that height.

## Fix

In `mod/src/hidden_sides.c` (`emit_from`, `subtract`, `fill_rest`):
- After a piece is emitted from its source plane, the parts it covered are subtracted from the piece.
- Each leftover takes the next face further back at its own centre, up to 3 planes deep.
- With nothing behind, it is laid over a whole tile chosen as for a piece with no source (`matching_side`, else `nearest_side`).
- Pieces laid over another tile (misfits, earth) are not changed.

## Checks

- **See-through holes** (level rays along ±x and ±z that pass behind some face but meet none turned towards them), base (the last commit plus ticket 25) against this fix, on the 339 cached map files:
  - 271 files are byte for byte the same, 68 change.
  - In total, hole area falls from 363,055 to 175,852 samples. The town maps gain the most: `bg000_52` 18,120 to 1,013, `bg300_53` 16,264 to 1,283, `bg000_0C` 13,130 to 895.
  - `bg000_05`: the hole is closed. Two 6-sample slivers remain outside the map's corner.
  - 15 files score worse. These are floating maps (`bg022_01`, `bg021_05`, `bg111_*`, `bg120_05`): their hanging columns were cut into diagonal slivers and are now whole, and the longer columns are counted from behind. Rendered at Yaw 180, `bg022_01` looks tidier.
- **The user's saved maps** (copies of all 7 files in `mod/edits/`) apply with 0 missed. `bg000_02` applies 207 of 207, where 206 applied before: a painted tile sat on a hole.
- Build time over the 339 files is 4.8 s, against 4.7 s before; the slowest is 49 ms.
- The ASan/UBSan build is clean on 7 maps, and the DLL builds.
- Not seen in the game.

## Related

- Ticket 27: a house's back left open under a hip roof (`bg000_07`), a separate cause.
- Ticket 28: floating maps' hanging walls have gaps (`bg021_04`).

## Comments

- 2026-12-06, preview for review (no code changed): https://claude.ai/artifact/2HQ1v1YDVitWC3obbVjrCh
  - **Before / after:** after is today's generator (`49f5752`); before is the same source with only this ticket's rule off (the `fill_rest` call in `emit_piece` removed, in a private copy). Your painted tiles are applied to both on `bg000_05`, `bg000_08`, `bg000_0D`. The sky is bright yellow; pink marks pixels that moved by 16 or more of 255, pale blue fainter shifts (a wall row's light levelled again).
  - **Pictures** (`analysis/ticket26/pics/`, gitignored; `index.html` there is the page). 7 cases, each `NAME-before.jpg`, `NAME-after.jpg`, `NAME-changed.jpg`: `bg000_05_c0_t00-270-house`, `bg000_05_c0_t00-270-close`, `bg000_08_c0_t00-135-close-a`, `bg000_08_c0_t00-135-close-b`, `bg000_0E_c0_t00-135-close`, `bg300_53_c0_t20-270-close`, `bg000_0D_c2_t00-180-close`. Pink: 0.15% to 3.6% of each picture. The tools that made them are in `analysis/ticket26/tools/` and `src/`.
  - **What they show:** the reported hole on `bg000_05` (x 0, z 17, step 16) is closed and shows the tile you painted there. Triangle holes beside hips on `bg000_08` (two houses), `bg000_0E` and `bg300_53` t20 are closed.
  - **Looks wrong after:** on `bg000_0D` (x 2, z 25, beside a chimney) there is no face further back, so the fill is laid over a whole tile chosen by matching edges: the map edge's sandstone earth, a dirt patch in the house's wall. On `bg000_08` (house at z 20, unpainted) the fill's half-timbering does not line up with the tile beside it. Both are paintable in the editor.
  - **Today's reach:** with tickets 25, 27, 29 and 33 in, switching this rule off still changes all 45 town-map files tried (`bg000_*`, `bg300_*`, `bg301_0C`); it adds about 1 to 39 tiles' worth of wall per file, most on `bg000_08` (39) and `bg000_0D` (27).
  - **Question:** where a fill has nothing behind it inside a house (`bg000_0D`), should it prefer the same house's wall over the map edge's earth? That would be a new ticket.

- 2026-12-06, the user, on the preview: "26 and 31 are good". Accepted. The open question (should a fill with nothing behind it prefer the house's own wall over the map edge's earth, as on `bg000_0D`) was not answered; no ticket was written for it.
