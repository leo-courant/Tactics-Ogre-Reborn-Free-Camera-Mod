# 46: Half-transparent tiles higher up the new walls

**What to build:** A new wall shows no cut-out (half-transparent) tile except where the game's own fringe would: no lattice of holes part-way up a wall.

Found by the agent on ticket 34's round 3 (2026-12-06). Written as its own ticket because the fix changes which tile every new wall takes, on ground maps too.

**Blocked by:** 34 (dispatcher, 2026-12-06: both change which faces and tiles the generator builds)

**Status:** blocked (2026-12-06): waits for ticket 34, which reworks the same new walls; triaged ready-for-agent by the user ("do your recommendation")

## What is known

- Some tiles the generator borrows for new walls are transparent between their points (the stalactite fringe tiles). The game cuts those texels out, so a wall that takes such a tile above its lowest row has holes to the sky.
- Ticket 34's round 2 pictures didn't cut out transparent texels, so they hid this; round 3's do. With the cut-out, today's deep walls on floating maps show as a lattice of holes.
- Ticket 34's round 3 rule keeps cut-out tiles to a wall's lowest row on floating maps. They remain higher up on `bg111_01`, `bg111_08` and `bg111_11` at 180° (fewer than today).
- Not known: how many ground maps have such tiles in new walls, and how it looks in the game (only offline renders so far). The editor's own preview may or may not cut the texels out; if it doesn't, the user has been painting without seeing these holes.

## To find out first

- A census over all map files: new-wall tiles with transparent texels above the lowest row, per map.
- One such wall seen in the game.
- Whether the editor shows the holes.
