# 54: The crumbling rocks hang along the bottom of every floating base

**What to build:** On every floating map (ticket 34's 16, ticket 50's `bg021` ruins, any the floating test finds), the flat base keeps its straight bottom line, and the game's crumbling rock fringe hangs below it along the bottom edge, as it did along the bottom of the walls before ticket 34's round 8.

Asked by the user, 2026-12-07, on ticket 50's preview (`bg021_06` at 90°, before and after): "i never had an issue with the crumbling rocks, especially at the bottom it looks great. [...] The fix for the jagged edges, though, is great." Then, to the dispatcher's proposal (keep the flat base, bring the fringe back along its bottom on every floating map, `bg111` included): "yes bring the crumbling rocks back".

**Blocked by:** none

**Status:** wontfix (2026-12-07): superseded by ticket 55, which drops the flat base; the crumbling fringe comes with the game's own side shape there

## What is known

- Ticket 34's round 8 (its "Round 8" section, point 4) dropped the rock points on the bottom row so the bottom is one straight line. That is what removed the fringe; it is the rule to change.
- The user's straight-line test (ticket 34, 2026-12-07) is about the base's geometry: blocks ending at one depth, no single-triangle spikes. The fringe is a texture with cut-out points hanging under that line; it is wanted, the jaggedness of the geometry is not.
- Textures are otherwise the user's to paint; this ticket only restores the fringe as the game draws it under its own walls.

## Acceptance

- [ ] Along the bottom edge of every floating base, the crumbling rock fringe hangs, as in ticket 50's "before" pictures, on every side the turned views show
- [ ] The base's geometry is still flat and closed: ticket 34's checker (flatbad, runbad, tri1base, gaps inside blocks, holes, slits, loose, stilts, teeth) no worse than today, counting the fringe's cut-out points as the intended edge, not as holes or spikes
- [ ] 0° pixel-identical to the unmodded game; ground maps byte for byte as today; ticket 48's cuts (e.g. `bg111_10`'s bridge, now in `mod/edits/`) still work, with the fringe along the cut undersides too
- [ ] Previews (yellow sky) of the 16 + `bg021` maps before and after at 90°, 180°, 270°; then built into the mod and seen in the game on one `bg111` map and one `bg021` map

## Comments

- 2026-12-07, dispatcher: the agent was stopped part way through its offline previews (work files in `analysis/ticket54/`, nothing committed, `mod/src` untouched) when the user, seeing ticket 53's in-game shots, asked for the turned views to match the default view: a bottom that climbs with the terrain, no flat base. Ticket 55 does that, and the fringe along the bottom comes with it.
