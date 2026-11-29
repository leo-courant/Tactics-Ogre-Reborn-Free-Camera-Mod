# 32: New walls come out black under a dark top

**What to build:** No new wall comes out black when the wall it mirrors is lit. On dungeon and cave maps the backs of the rim walls and towers showed as black slabs from behind.

Found by the user on 2026-11-29 in the editor, on `bg175_06_c0_t00`: "some maps have dark walls on the side, find them all and fix it for all".

**Blocked by:** none

**Status:** done (2026-11-29), approved by the user from the offline renders

## Cause

- Step 9 of `docs/hidden-sides-build.md` lights a new vertex from the solid's own top above it (near light), then levels each wall row to its far side's mean brightness.
- Dungeon and cave maps paint the tops of their rim walls and towers black (vertex colour 0): `bg175_06`'s towers are black at y = 12.66, while their fronts are lit.
- Lit from a black top, the new wall is black. The levelling can't help: a row whose near light sums to 0 is skipped, and the factor is capped at 2.

## Fix

In `mod/src/hidden_sides.c`, `level_light`: a new vertex whose near light is under a quarter of its far light keeps its far side's light (`scale = 0`, as a vertex with no top above already does). It is left out of its row's levelling, so it doesn't drag the rest of the row up. Where the far side is dark too (a void floor), it stays dark.

## Checks

- **All 394 map files** (`analysis/darkwalls/`): new vertices that came out black (luminance under 8) against a lit far side (24 or more):
  - Before: 148,869, on 36 files: `bg009_03`, `bg021_04`, `bg021_05`, `bg105_01`–`07`, `bg112_01`, `bg121_01`–`05`, `bg140_01`, `bg165_01`–`05`, `bg170_01`, `03`, `05`, `bg175_06`–`08`, `bg180_02`, `04`, `10`, `bg185_01`, `05`, `bg190_09`, `11`, `bg195_04`, `07`.
  - After: 56, on 3 files. `bg021_04` and `bg021_05` are night maps whose far side is dark too (mean 28 to 31); `bg185_05` has 2.
  - Other maps: 1 to 43 vertices each switch to far light (single shadowed spots); the levelling of the rest of their rows shifts slightly.
- **Painted tiles:** 8 affected maps have painted tiles (`bg009_03`, `bg105_05`, `bg105_07`, `bg121_02`, `bg121_05`, `bg140_01`, `bg165_04`, `bg180_02`). Those tiles were black too and are now lit. The edits files are not touched.
- `tools/editor/meshes.py check` passes. The ASan/UBSan build (`tools/hstest/run.sh`) is clean on 4 maps. `make dll` builds.
- Offline renders at Yaw 180, before and after, for 10 maps. Not yet seen in the game.

## Done marks taken off

The user asked to unmark the maps they had marked done while their walls were black, so they get looked at again. The `done` line was removed from 8 edits files, nothing else changed (backups in `analysis/darkwalls/edits-backup-2026-11-29/`): `bg009_03`, `bg105_05`, `bg105_07`, `bg121_02`, `bg121_05`, `bg140_01`, `bg165_04`, `bg180_02`. `bg121_05` and `bg165_04` had no painted tiles, so their files now hold only their mesh line.

`bg021_03` stays done: it is touched only through its night mesh `bg021_04`, which had 14 dark vertices on a map dark on both sides.

## Open

- The far side's light keeps its own shading, so some walls show horizontal bands where the wrapped earth tiles come from rows of different brightness (`bg175_06`'s tower foot).
- The dark tops themselves are the map's own and stay black.

## Comments
