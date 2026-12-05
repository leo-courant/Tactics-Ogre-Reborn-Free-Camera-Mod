# 36: Holes in the game's own map mesh

**What to build:** Decide whether the mod fills holes that are in the game's own mesh, not in the Hidden Sides.

Found by the user on 2026-11-29 in the editor, marked with holes:
- `bg014_0D_c3_t00`: "map seems split in two, gap in the middle"
- `bg200_01_c0_t00` (Almorica Castle's hall, not a Battle): "center piece has a rectangular hole. maybe a geometry issue"

**Blocked by:** none

**Status:** wontfix (user, 2026-11-29: "where shapes actually don't have geometry then leave it")

## What was found

- `bg014_0D`: column x = 16 has no triangle at all, across the whole map's depth (z 4 to 7). The wall walk is broken by a one-cell breach from top to bottom; the stock game has it too. The new faces on either side of it are as they should be.
- `bg200_01`: the hall floor has a 5 × 1 opening (x 3 to 8, z 3), with blue walls around it and nothing at its bottom. Something the game draws separately probably sits there (a carpet, a table, an effect); not checked in the game.
- Neither is a gap the generator leaves: no rule closes a solid there, because there is no top.

## Options

1. Leave both: they are the game's.
2. Check `bg200_01` in the game first, then decide.
3. Fill: a floor at the bottom of `bg200_01`'s opening, or walls across `bg014_0D`'s breach. Both add geometry the stock camera would see.

## Decision

- Left as the game has them (option 1). Where the game's mesh has no geometry, the mod adds none.
