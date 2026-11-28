# 28: A floating map's hanging walls have gaps you can see through

**What to build:** The hanging walls under a floating map's floor are either closed or cut off, so that seen from behind, they no longer show gaps to the sky.

Found by the user on 2026-11-28 in the editor, on `bg021_04_c3_t00` (30×21): "this map also has holes".

**Blocked by:** none

**Status:** done (2026-11-28) by ticket 29: the user chose option 1 (close the skirt), on every map

## What was found

- `bg021_04` is a floor over the void. Its new −x and −z walls hang from step 14 down to step 3 only where the far side has a face behind them (rock pillars under the +x and +z edges).
- Rule 6 of `docs/hidden-sides-build.md` drops pieces with no face behind them. Between the pillars, then, there's no wall, and you see through to the far side's walls from behind, culled, so to the sky.
- See-through gaps along +x: z 1 to 2, 2 to 5, 7 to 8, 9 to 10, 12 to 13 and 15 to 16, each steps 3 to 14. The same along +z.
- Already a known limit ("Floating maps", `docs/hidden-sides-build.md`). Ticket 26 makes the pillars under `bg022_01` whole but doesn't close the gaps.

## Decision needed

1. **Close the skirt:** every hanging wall runs down to the lowest pillar's foot. It is solid, but it hides the pillars' shape from behind.
2. **Cut the skirt:** new walls stop at the floor's own thickness, its first step or two, and the pillars stay open from behind.
3. **Leave it** for the editor, by painting. That doesn't work: painting only retextures faces that exist.
