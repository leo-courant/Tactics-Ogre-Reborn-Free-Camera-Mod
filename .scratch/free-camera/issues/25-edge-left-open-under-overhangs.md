# 25: The map's edge is left open under a roof's overhang

**What to build:** Where a house stands on the map's −x or −z edge and its roof's overhang or chimney reaches past that edge, the generator still builds the edge wall under it, from the ground to the house's top. Before this, the map had a slot cut through it from top to bottom there, a "divide in the map".

Found by the user on 2026-11-28 in the editor, on `bg000_02_c2_t00` (21×12): "a gap that needs to be filled otherwise there will be a massive divide in the map".

**Blocked by:** none

**Status:** ready-for-agent (review round 1)

## Cause

- The town maps model a house's roof running on past the map's edge: an overhang, or a chimney, up to one cell beyond it (z = −1 on `bg000_02`).
- The generator builds a −a face where the top drops across a line (step 3 of `docs/hidden-sides-build.md`). The top just beyond the edge was the overhang, at the house's own height, so it saw no drop and built nothing.
- The overhang's own outline runs diagonally (a hip), and diagonal edges get no faces, so nothing closed that stretch. You looked into the house from behind and through to the sky.

## Fix

In `mod/src/hidden_sides.c`:
- Each cell of the tops grid is checked once at 9 points. A cell the tops don't cover at all 9 is not ground.
- On a whole-cell line, the low side's top (the foot of the new face, and the foot's paint) is read through `ground_beyond`, which counts such a cell as the ground.
- Off-grid lines (a chimney's own sides) and the light are unchanged.

## Checks

- **Outer-edge holes** (cells along x = 0 and z = 0 whose top stands above the ground but no −a face covers a height step), offline on all 394 map files:
  - Full-height holes, before the fix: 35 files. 27 are town maps with an overhang or chimney past the edge (`bg000_*`, `bg300_51`, `bg300_53`, `bg301_0C`); all 27 are closed.
  - 8 other files keep full-height holes. Not looked at; their cause is something else (no overhang):
    - the `_99` maps (`bg006`, `bg008`, `bg011`, `bg012`, `bg014`, `bg021`), 2 steps high;
    - `bg021_03` (one −x cell), `bg209_01` (one −x cell).
  - The partial holes on sloped and irregular maps (`bg1xx`, `bg2xx`) are unchanged.
- **35 of 394 files change**, the 27 above and 8 more:
  - `bg000_09` (2 files), `bg000_56`, `bg300_56` (2 files): a few pixels.
  - `bg214_01`, `bg215_01`: two walls at a ragged edge reach a little lower.
  - `bg022_01`: no visible change.
  - The other 359 files are byte for byte the same, Golyat (`bg000_01_c1_t00`, painted by the user) and Almorica included, also in modes `t13` and `t16`.
- `tools/editor/meshes.py check` passes: `bg000_01_c1_t00.txt` applies 289 painted tiles.
- The ASan/UBSan build (`tools/hstest/run.sh`) is clean on 7 maps, and the DLL builds.
- Not yet seen in the game.

## Comments

- Preview (2026-11-28): https://claude.ai/artifact/SFry531CW2UGvHvqPr69SV

- 2026-12-06, the user, on the preview: "the first screenshot seemed good, but the last 4 ones there's no difference between the before and after."
  - Dispatcher's reading: either the fix does nothing on those four maps, or the preview shows them from an angle or place where the change can't be seen. Find out which, per picture.
