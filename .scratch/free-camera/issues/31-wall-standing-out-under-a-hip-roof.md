# 31: A wall stands out of the map under a hip roof past its edge

**What to build:** Where a hip roof's end reaches a cell past the map's −x edge, the generator builds no wall under it. Before this, a flat wall a cell wide stood out of the map there, going from the roof down to the ground, with nothing behind it.

Found by the user on 2026-11-29 in the editor, on `bg000_0C_c2_t00` (24×21): "weird 2d sticking out geometry here. fix without changing my painted tiles in the other sections".

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## Cause

- On the town maps a house on the −x edge has a hip roof whose end runs on to x = −1, over nothing (`bg000_0C`: at z = 4 to 5 and z = 11 to 12).
- Across the roof's end (the whole cell line z = 4, x from −1 to 0), the top drops from the roof to nothing. Step 3 of `docs/hidden-sides-build.md` read that as a solid needing a −z face, and built one from the ground up to the roof.
- This was there before ticket 25; ticket 25 only changed the edge wall at x = 0.

## Fix

In `mod/src/hidden_sides.c`:
- After ticket 25's partial cells, the grid's border columns and rows in which no cell is covered whole are marked past the map's edge (`outx`, `outz`).
- `past_edge`: on a whole cell line, a stretch whose solid side lies in such a column or row builds no face.
- Off-grid lines are unchanged: the sides of a chimney standing 0.125 past the edge are still closed.

## Checks

- **All 394 map files** in modes `on`, `t13` and `t16`, against the generator without the fix: 19 files (12 meshes) change, all town maps with a roof past the edge (`bg000_02`, `0A`, `0C`, `0D`, `0E`, `0F`, `10`, `52`, `bg300_51`, `bg300_53`, `bg301_0C`). The other 375 are byte for byte the same.
  - Only triangles past the map's edge (x or z below 0) are removed; none are added.
  - Inside the map, a few faces on the same line as a removed wall keep their place and texture but take a slightly different light (8 triangles on `bg000_0C`).
- **Painted tiles** (the exported edits):
  - `bg000_0C`: 628 applied (651 before). The 23 now missed are all on the removed walls (`-z 4 -1 *`, `-z 11 -1 16`).
  - `bg000_0D`: 487 (518). The 31 missed are all `-z 4 -1 *`.
  - `bg000_0F`: 140 (167). The 27 missed are all `-z 6 -1 *`.
  - `bg000_02`, `bg000_05`, `bg000_04`, `bg000_06` files: unchanged counts.
  - The edits files are not touched. The missed lines stay in them and are skipped.
- `tools/editor/meshes.py check` passes. The ASan/UBSan build (`tools/hstest/run.sh`) is clean on 6 maps.
- Not yet seen in the game.

## Comments

- 2026-12-06, preview for review (no code changed): https://claude.ai/artifact/4RZ8r1zPWnG5cUf7jyGzMC
  - **Before / after:** after is today's generator (`49f5752`); before is the same source with only this ticket's rule off (`past_edge` always 0, in a private copy). Your painted tiles (copies of the edits files; `mod/edits/` not touched) are applied to both on `bg000_02`, `0C`, `0D`, `0F`, `10`. The sky is bright yellow; pink marks pixels that moved by 16 or more of 255, pale blue fainter shifts.
  - **Pictures** (`analysis/ticket31/pics/`, gitignored; `index.html` there is the page). 11 cases, each `NAME-before.jpg`, `NAME-after.jpg`, `NAME-changed.jpg`: `bg000_0C_c2_t00-135`, `bg000_0C_c2_t00-180-close`, `bg000_0D_c2_t00-135`, `bg000_0D_c2_t00-180-close`, `bg000_0F_c1_t00-135`, `bg000_0F_c1_t00-180-close`, `bg000_0A_c2_t00-135`, `bg000_10_c0_t00-135`, `bg000_0E_c0_t00-225`, `bg000_02_c2_t00-225`, `bg300_53_c0_t20-135`. Pink: 1.4% to 10.4% of each picture. Tools in `analysis/ticket31/tools/` and `src/`.
  - **What they show:** on each map the strip standing out past the edge, from the ground to the roof, is gone and the roof's hip end overhangs the sky. Only triangles past the edge are removed (none added) on all 11 meshes rendered.
  - **Your painted tiles that no longer apply** (counts reproduced: `0C` 651 → 628, `0D` 518 → 487, `0F` 167 → 140): on `bg000_0C` the wall at z 4 (steps 0–18 the −x edge's stone `side +x 24 3`, 19–21 `top 1 9`) and the top step of the wall at z 11; on `bg000_0D` z 4, 31 steps of sandstone `side +x 16 14`; on `bg000_0F` z 6, 27 steps of `side +x 16 8`. The before pictures show them.
  - **Looks off after:** on `bg000_0D` a small dark window fragment shows in the edge wall where the strip stood (x 0, z 4, steps 21–22): tiles the strip hid, never painted. Paintable.
  - **For the user to decide:** whether losing the painted strips on `0C`, `0D`, `0F` matters (they stood outside the map).

- 2026-12-06, the user, on the preview: "26 and 31 are good". Accepted, the painted tiles on the removed strips of `bg000_0C`, `0D` and `0F` included (the edits files keep those lines; they are skipped).
