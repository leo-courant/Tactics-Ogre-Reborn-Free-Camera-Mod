# 25: The map's edge is left open under a roof's overhang

**What to build:** Where a house stands on the map's −x or −z edge and its roof's overhang or chimney reaches past that edge, the generator still builds the edge wall under it, from the ground to the house's top. Before this, the map had a slot cut through it from top to bottom there, a "divide in the map".

Found by the user on 2026-11-28 in the editor, on `bg000_02_c2_t00` (21×12): "a gap that needs to be filled otherwise there will be a massive divide in the map".

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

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

- 2026-12-06, review round 1: the fix was working on those maps; the preview hid it. No code changed. New preview: https://claude.ai/artifact/AGm4wWWQkGYuzsPBWCE764
  - **Per old picture** (share of pixels differing between its before and after halves):
    - `bg000_0C`: 10.5%. The fix worked. The open slots were drawn dark blue between dark walls.
    - `bg000_52_c1`: 1.4% by brightness. The fix worked. The slot was dark blue, the wall filling it dark brown, about as bright.
    - `bg000_04`: 0.1%. Wrong angle: the gap is a slit 0.4 of a cell wide under a chimney, 5 pixels wide from 180°. It shows from 270° (the −x slit) and 90° (the −z slit).
    - `bg214_01`: 0.4–0.7%. A side effect of a few pixels, not this fault. Dropped from the preview.
  - **New pictures** (`analysis/ticket25/`, gitignored; `index.html` there is the preview page). 12 cases, each `NAME-before.jpg`, `NAME-after.jpg`, `NAME-changed.jpg`:
    - `bg000_02_c2_t00-180`, `bg000_02_c2_t00-135-close`, `bg000_0C_c2_t00-225-close`, `bg000_52_c1_t00-135-close`, `bg000_04_c0_t00-270-close`;
    - `bg000_0A_c2_t00-225-close`, `bg000_0D_c2_t00-225-close`, `bg000_0E_c0_t00-135-close`, `bg000_0F_c1_t00-225-close`, `bg000_10_c0_t00-225-close`, `bg300_51_c0_t00-225-close`, `bg300_53_c0_t20-225-close`.
    - The sky is drawn bright yellow, so a hole can't be taken for a dark wall. Each view is framed on the gap. `-changed` marks every differing pixel pink: 2.6% of the whole-map view, 8.7–30.2% of the close-ups, 0.2% on `bg000_04` (the slit).
    - Before is the generator of the commit before the fix (`d60bf90^`), after is today's, so the pink also shows tickets 27, 31 and 33 (small patches at roof edges and house backs).
  - **Finding: ticket 27's eaves rule closes the same slots by itself.**
    - With the eaves rule off, this ticket's rule changes 36 of 394 files (the town maps above, and `bg000_99` and `bg206_01` among the rest).
    - With both in, as committed, turning this ticket's rule off changes 8 files: `bg000_09` (2), `bg000_56`, `bg300_56` (2), `bg000_99`, `bg022_01`, `bg206_01`. At 8 yaws, whole map, 7 of them render pixel for pixel the same; `bg206_01` differs by 78 pixels.
    - Both rules are kept. Nothing was removed.
  - **Checks (2026-12-06):**
    - Default View: at 0° before and after render pixel for pixel the same on `bg000_02`, `bg000_0C`, `bg000_52_c1`, `bg000_04`, `bg214_01`.
    - See-through pixels counted by `analysis/holes/holes` (8 yaws), before → after: `bg000_02` 1590 → 120, `bg000_0C` 5684 → 210, `bg000_52_c1` 10407 → 572, `bg000_0A` 4435 → 157, `bg000_0D` 9230 → 460, `bg000_0E` 4757 → 497, `bg000_0F` 4452 → 138, `bg000_10` 5877 → 398, `bg300_51` 3094 → 99, `bg300_53_c0_t20` 8911 → 575. These counts include the other tickets' fixes.
    - Sanitizer build (the flags of `tools/hstest/run.sh`) clean on 7 maps. Golyat's edits: 289 applied, 0 missed. `mod/edits/` not touched.
  - **Not seen in the game** (the Steam client was not running). Still to look at there: a battle on one of these town maps, turned 180°, the back edge under the houses; and that the new wall's light looks right, which the offline render only guesses.
- 2026-12-06, the user, on the new preview: "ticket is good". Accepted.
