# 35: Paint the diagonal walls in the editor

**What to build:** The editor can paint the new walls under diagonal edges (ticket 27), like any other new tile, and the mod applies those edits.

**Blocked by:** 27

**Status:** wontfix (2026-11-29: ticket 27 builds flush walls on cell lines instead of diagonal ones; they are ordinary tiles)

## Why

- Ticket 27 adds walls under diagonal top edges: 47 map files, 10 of them marked done (Golyat among them). They take the generator's tile.
- An edit names a tile by face (−x or −z), plane, cell and step. A diagonal wall has none of these, so `hs_build` records it as kind 0 and the editor's eyedropper and brush skip it ("no tile recorded for this face").

## Open questions

- How to name a diagonal tile so the name survives generator changes: the top edge it hangs from (its two ends), plus a step and the position along the edge?
- What a 45° tile shows: one cell's texture stretched along the edge (about 0.7 of a cell per tooth), or cut along the edge's length?
