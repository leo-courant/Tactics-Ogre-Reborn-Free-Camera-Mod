# 55: A floating map's turned sides look like the default view's: the bottom climbs, no flat base

**What to build:** On a floating map, a side seen in a turned view looks the way the game draws the map's own sides in the default view: each column's side ends a short way under its top, in the crumbling rock fringe, so the bottom climbs and falls with the terrain. No flat base reaching down to the island's deepest point.

Asked by the user, 2026-12-07, after ticket 53's in-game page of `bg111_10`, with two screenshots in `analysis/ticket55/user/`:
> "this side angle i show in the screenshot is a floating island. you can see the map climbing up and having no bottom to it (the bottom also climbs). but when turned, for that very same face, it gains that entire face and bottom. ideally, it is consistent with the default view. where the bottom also climbs. the 2 views aren't consistent, and the game's default is much better."

- `1-default-view-bottom-climbs.png`: the game's starting view. The island's right side steps up with the terrain; each column hangs a short way under its top and ends in crumbling rocks; under them, sky.
- `2-turned-view-full-face.png`: a turned view of the same kind of face: one tall wall straight down to the flat base.

**Blocked by:** none. Previews first, the user decides.

**Status:** in progress (2026-12-07): offline previews first

## What this reverses, and what it keeps

- **Reverses ticket 34's round 8 flat base** (and ticket 50's, which applied it to the `bg021` ruins). Round 8 made every block of an island reach its deepest underside on the user's request of the same morning ("we want the map blocks to all start at the same y"). Seeing it in the game, the user now prefers the default view's look. Ticket 54 (fringe along the flat base) is dropped for this.
- **Keeps** what the user asked for in ticket 34 and still holds:
  - no sky slots between columns and no faces with nothing behind them (no "2D faces that are bare");
  - no single-triangle spikes; the jagged ends were the half-drawn tiles, not the fringe (the fringe at the bottom "looks great");
  - every side at least one cell deep;
  - 0° exactly the unmodded game; ground maps byte for byte as today;
  - ticket 48's base cuts in `mod/edits/` (e.g. `bg111_10`'s bridge) still apply, or become unnecessary and harmless.
- On 2026-11-29 the user said: floating maps should "rise, like a floating island"; a base down to the lowest point "is like turning a slim and slick body into a cube".

## The measure (the agent turns this into checks)

- **Consistency with the default view:** for each side a turned view shows, its depth under its top, column by column, matches how deep the game's own sides hang at the default view on that map (e.g. mirror the depth profile of the game's +x/+z sides onto the -x/-z sides the mod builds). The agent measures the game's own depth profile per map first.
- The fringe ends each side as the game's do.
- Ticket 34's checker on the holes, slits, bare faces, single triangles and depth checks.
- Look at `bg111_10` from the user's angles first: the turned view of the island side should read like picture 1.
