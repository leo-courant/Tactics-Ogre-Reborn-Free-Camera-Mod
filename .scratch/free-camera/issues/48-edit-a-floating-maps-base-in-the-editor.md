# 48: Edit a floating map's base by hand in the editor

**What to build:** In the editor (`make editor`), the user can delete chosen blocks of a floating map's base, per map, for looks. The base ticket 34 builds stays the working default; after a deletion the map is still closed (no sky slots, no bare faces), and the mod draws it the same way.

Asked by the user, 2026-12-07, accepting ticket 34's round 8 (a flat base per island, much deeper than before): "we will go with that depth for now, maybe later we can look at editing it ourselves in the make editor, to remove blocks etc".

**Blocked by:** none (34 accepted 2026-12-07)

**Status:** ready-for-agent (2026-12-07, the user)

## Notes

- Ticket 34's round 8 makes every block of an island reach the island's deepest underside. Tall parts look like solid blocks; on 2026-11-29 the user had wanted floating maps to stay "slim and slick".
- Today the editor paints tiles but can't change geometry, and the front faces ticket 34 adds aren't paintable there (see ticket 34).
- Must not touch the user's existing `mod/edits/` files; whatever format holds base edits has to sit beside them.

## The user's request (2026-12-07)

"add a ticket for the editor to delete certain blocks such that the basis of it is functional. and then i can delete the blocks for artistic reasons. for example attached map image looks so much better with that floating bridge."

- The picture, `analysis/ticket48/user-bg111_10-card.png`: the editor's card for `bg111_10_c0_t00`, where a long thin bridge crosses the map with sky under it. With round 8 the bridge's island gets a flat base down to the deepest point; the user wants to be able to delete the blocks under it so it floats again.
- Dispatcher's reading: "the basis is functional" = the generated base is the default and always closed; the user's deletions are on top of it, and whatever a deletion exposes gets its faces, so nothing opens to the sky. The checks of ticket 34 (holes, slits, bare faces, single triangles, flat bottom per remaining run) still pass after a deletion, except where the user deliberately made a gap.

## Acceptance

- [ ] In the editor, a tool selects blocks of the base (a column below a cell, or a range of steps) and deletes them; undo/redo; saved per map beside the painted tiles, without rewriting the user's existing `mod/edits/` files' content (a new line kind or a new file; the agent says which and why)
- [ ] After a deletion, the faces around the gap are built, textured like their neighbours, and paintable
- [ ] The mod reads the deletions and draws the same as the editor (checked offline with `tools/hstest` and once in the game)
- [ ] Maps without deletions come out byte for byte as today
- [ ] `bg111_10`'s bridge shown floating, as a worked example, in a preview (the user decides whether to keep it; the agent does not save it into `mod/edits/`)
- [ ] `tools/editor/README.md` says how to use it
