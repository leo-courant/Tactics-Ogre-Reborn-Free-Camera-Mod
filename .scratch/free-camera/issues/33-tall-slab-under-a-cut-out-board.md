# 33: A tall slab stands under a cut-out board's cap

**What to build:** A prop modelled as a flat cut-out (a board traced by triangles, with a thin strip of top) gets new faces only inside its outline, not a slab filling the rectangle under its cap.

Found by the user on 2026-11-29 in the editor, on `bg214_01_c0_t00` (Coritanis Castle's execution ground), marked with holes: "there is a weird upwardly stretched 2d structure near the lake on the stone block".

**Blocked by:** none

**Status:** ready-for-agent (review round 2)

## Cause

- The gallows on the stone block (x 6.8 to 7, z 5 to 6) is two boards, a +x face at x = 7 and a +z face at z = 6, their triangles tracing the gallows' outline from step 6 up to 6.94. A strip of top 0.16 wide caps them.
- The generator built −x walls under the strip down to the block. Pieces outside the board's outline have no face behind them and, since ticket 29, take a borrowed tile, so the wall filled the whole rectangle: a tall pale slab seen from every turned view.

## Fix

- `thin_board` in `mod/src/hidden_sides.c`: a piece with no source is dropped when a +a face stands within 0.3 beyond its plane and the top 0.3 past the plane is below the piece.
- That alone left one board of the gallows showing from behind (user, 2026-11-29: "they don't look like gallows at all... only 1 face of the gallows is rendered"). `build_boards`: every +a triangle with no solid behind it is drawn again facing −a, in place, so a cut-out shows from every side. 50 map files, 2,968 triangles; the editor can't paint them (kind 0).
- `docs/hidden-sides-build.md` step 6. Checks are in ticket 27 (same run).

## Comments

- Preview (2026-11-29): https://claude.ai/artifact/9CocQx6ALjhG6QwRjmuW2r

- 2026-12-06, the user, on the same preview (the gallows, `bg214_01_c0_t00`): "the gallows are not good. They still look like it's missing a lot of textures or something."
- 2026-12-06, the user, a little later: "the gallows look messed up even in the before screenshot."
  - Dispatcher's reading: the fault may not come from this ticket's change, or from the Hidden Sides at all. Check first how the gallows look in the stock game's own mesh and in the preview's renderer (cut-out textures, transparency) before changing the generator.
