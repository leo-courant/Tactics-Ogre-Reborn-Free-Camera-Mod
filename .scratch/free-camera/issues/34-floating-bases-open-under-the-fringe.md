# 34: Floating maps are open under their front fringe when turned

**What to build:** Seen turned, a floating map's base has no slots to the sky.

Found by the user on 2026-11-29 in the editor, marked with holes:
- `bg111_05_c0_t00`: "missing sides in the elongated areas on the side at the base all around"
- `bg111_07_c0_t00`: "sides of map"
- `bg111_10_c0_t00`: "sides have holes in them, at the base"
- `bg022_01_c0_t00`: "sides of pillars"

**Blocked by:** none Previews first, the user decides.

**Status:** in progress (2026-12-06)

## What was found

- These maps float. The game's own +x and +z sides end in a ragged rock fringe (stalactites), at different depths per column, well above the mesh's lowest point (`bg111_10`: −0.7 to −2.0; `bg111_07` goes to −3.7).
- Since ticket 29 every new −x and −z wall goes down to the lowest point.
- Turned (Yaw 45, 315), you see a stock +x side and a new −z wall together. Under the stock side's fringe there's nothing until the new wall's back, which the game culls: slots of sky between thin columns. Offline, most of these maps' see-through area is at Yaw 0, 45 and 315 for this reason.

## What the user wants (2026-11-29)

- No block and no stilts: "we don't want these massive stilts to add a giant base under the map". The map "is supposed to rise, like a floating island"; closing it down to the lowest point "is like turning a slim and slick body into a cube".
- "Before we resort to that method, we should be able to do better."
- Not decided yet. Investigate properly when this ticket is picked up; nothing below is built into the mod.

## Prototypes shown (offline, scratch copies only)

Page with the pictures: https://claude.ai/artifact/7v3q9DPuscJm2hA8iqcfdW

1. **Close the fronts too, down to the lowest point.** Turned down: it raises the map on a block.
2. **The same, drawn only when turned.** Same block when turned.
3. **Back walls end where the face across ends.** Some columns still hang lower than others.
4. **Close to one base depth per map** (the median bottom of the fringe). Not answered; still adds a base.
5. **Walls end at the island's own underside.** The fringe's depth at each edge cell (lowest +x/+z face whose foot stands on nothing), spread over the map along +x and +z, smoothed, and kept a step below each cell's top; every new piece below its cell's underside is dropped. Nothing is added to the front, so Yaw 0 stays stock.
   - See-through samples, today → option 5: `bg022_01` 19,816 → 235; `bg111_07` 13,843 → 3,349; `bg111_05` 14,449 → 3,834; `bg111_10` 16,952 → 14,271 (its terraces float above each other).
   - Flaws seen: a stray strip behind `bg111_07` (a cell with no estimate); the lowest row doesn't use the stalactite tiles.

## To investigate

- Whether option 5's underside is the right model, and how to estimate it under cells far from any fringe.
- How to tell a floating map from a ground map, so ground maps keep ticket 29's closed backs.
- The bottom row's tiles (the fringe's stalactites) and what the underside itself shows from low angles.
- `bg111_10`: which of the remaining see-through is the map's own design.

## Comments

- 2026-12-06, the user, triage, after the dispatcher explained ticket 34 and recommended ready-for-agent for 34 and 18: "ok do that for those then". Ready for an agent, previews first: nothing goes into the mod before the user has judged the previews.
