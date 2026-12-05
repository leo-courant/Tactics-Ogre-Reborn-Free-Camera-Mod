# 27: A house's back is left open beside a hip roof

**What to build:** The back of a house next to a hip roof is closed, with no thin posts left standing in the gap.

Found by the user on 2026-11-28 in the editor, on `bg000_07_c0_t00` (28×30): "there is a hole in the map", between houses near a chimney.

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## What was found

- Around x = 22 to 23, z = 5 to 6, steps 16 to 22. Rendered offline at Yaw 180 and 270, the back of the house beside the chimney is open to the sky, with thin posts standing in the gap.
- The posts are new −x faces at x = 22.125 and 22.375: the generator stepping down a diagonal outline.
- The roof there is a hip: slope `n = (0, 0.63, 0.77)` from step 22 at z = 5 to step 19 at z = 6. The new −z face at z = 5 is only triangles (a gable shape), because the top just before z = 5 is another roof running diagonally.
- Guessed cause: diagonal outlines get no faces, since candidate planes run along x or z only (step 2 of `docs/hidden-sides-build.md`). Ticket 25 notes the same of an overhang's hip.
- Ticket 26's fix doesn't change it (the holes there are the same before and after).

Also found by the user on 2026-11-29: `bg000_0B_c2_t00` ("the back of some houses in the center uphill have some holes in their backs", marked with holes) and `bg000_10_c0_t00` ("this one also has a hole in the back of that house").

## Cause

- Two causes, both in `mod/src/hidden_sides.c`:
  1. Planes run along x or z only, so a top's diagonal outline had no wall under it. On `bg000_0B` the houses' ends are a sawtooth of gables (teeth half a cell deep, edges at 45°).
  2. The "posts": a stretch's U and L were read 0.001 inside its ends, the same distance as off the plane. A 45° edge crossing the plane at a stretch's end runs exactly through that sample point, so U jumped to the roof at one end and the stretch became a thin spike from the ground to the roof.

## Fix

- **First version (turned down):** walls along the diagonal edges themselves. The user, 2026-11-29: "the added walls here seem spiky, and diagonal, as opposed to being flush".
- **Built: eaves** (`eave_foot` in `mod/src/hidden_sides.c`; `docs/hidden-sides-build.md` step 3). Where the top runs on level across a whole cell line but ends along a diagonal within the next cell, the wall stands flush on the line and the roof's teeth overhang it.
  - Only where U equals L on the line, so no face that existed before changes for it.
  - The new walls are ordinary tiles: the editor paints them. Ticket 35 (painting diagonal walls) is no longer needed.
- `do_plane` reads a stretch 0.01 inside its ends (the posts).

## Checks

- **All 398 map files**, before (the working tree at the start of the day) against after, together with ticket 33:
  - See-through area (rays at 8 Yaws, 30° down; first face hit is a back face): 1,177,911 → 1,110,872 samples. 61 files better, 4 slightly worse (`bg000_56` +31, `bg000_99` +42, `bg218_01` +25, one more under 20: small spots, not looked at further).
  - `bg000_0B`: 5,368 → 462. `bg000_10`: 2,475 → 398. `bg000_52`: 4,463 → 572.
  - 56 files gain new tiles (3,096). 16 of the 113 maps marked done gain some: `bg000_01` 18, `02` 21, `03` 55, `04` 36, `05` 92, `06` 92, `07` 72, `08` 62, `0C` 58, `0D` 92, `0F` 43, `10` 71, `50` 48, `99` 45, `bg004_01` 1, `bg203_02` 2. They take the generator's tile until painted.
  - 21 files are byte for byte the same. The others change a few dozen triangles by the new reading point (rounding, or a spike gone).
  - Slowest build 46 ms (`bg300_50`, offline, no sanitisers), as before.
- **Painted tiles** (the exported edits, 129 maps): all apply as before except 4 that were painted on spikes now gone:
  - `bg000_03_c3_t00`: `-x 0 7 15`, `-x 0 7 16`, `-x 0 7 17` (191 of 194 apply).
  - `bg000_08_c0_t00`: `-x 0 22 20` (1,028 of 1,029).
  - The edits files are not touched; the missed lines stay and are skipped.
- The ASan/UBSan build (`tools/hstest/run.sh`) is clean on 8 maps. The DLL builds.
- Not yet seen in the game.

## Comments

- Preview (2026-11-29): https://claude.ai/artifact/9CocQx6ALjhG6QwRjmuW2r

- 2026-12-06, the user, on the preview: "the house is back and everything is good, but the gallows are not good." The gallows are ticket 33.
