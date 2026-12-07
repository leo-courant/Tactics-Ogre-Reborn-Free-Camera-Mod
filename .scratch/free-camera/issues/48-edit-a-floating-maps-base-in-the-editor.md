# 48: Edit a floating map's base by hand in the editor

**What to build:** In the editor (`make editor`), the user can take away (or add) blocks of the base that ticket 34 builds under a floating map, per map, and the mod follows the edit.

Asked by the user, 2026-12-07, accepting ticket 34's round 8 (a flat base per island, much deeper than before): "we will go with that depth for now, maybe later we can look at editing it ourselves in the make editor, to remove blocks etc".

**Blocked by:** 34

**Status:** needs-triage (2026-12-07): the user said "maybe later"

## Notes

- Ticket 34's round 8 makes every block of an island reach the island's deepest underside. Tall parts look like solid blocks; on 2026-11-29 the user had wanted floating maps to stay "slim and slick".
- Today the editor paints tiles but can't change geometry, and the front faces ticket 34 adds aren't paintable there (see ticket 34).
- Must not touch the user's existing `mod/edits/` files; whatever format holds base edits has to sit beside them.
