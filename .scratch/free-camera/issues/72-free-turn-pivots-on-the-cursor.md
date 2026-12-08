# 72: A free turn pivots on the cursor

**What to build:** When the player turns the camera freely (or with a flick, or R / T), the view turns around the cursor, so the cursor stays where it is on screen, as Triangle Strategy turns around what you are looking at. Today it turns around the ground point at the middle of the screen (ticket 37). With the cursor off-centre, a turn can sweep the view off the map.

Asked by the user, 2026-12-08 (dispatcher's Q38, "yes"). Found by ticket 67's agent: with the cursor off-centre, a stick turn from 130° on Almorica swept the view off the map (ticket 67, Findings).

**Blocked by:** none. Game lane: it changes `mod/src/` (the yaw pivot: `ground.c`, `keep_view.c`, `yaw.c`) and runs the game.

**Status:** in progress (2026-12-08)

## Read first

- ADR 0002's consequences, the ticket 37 part: why the pivot is a ground point, and what went wrong when it followed the game's target (cursor following at 180°, the keep-cursor-on-screen search that recursed).
- Tickets 41, 43, 47, 68: cursor following, the Bird's-eye clamp, the pan limits.
- Tickets 64, 65: free turning and the tilt.

## Decided

- **The pivot:** during a player turn (stick, flick, R / T, Tab + mouse), the pivot is the cursor's cell, at its height. When no cursor is shown, it stays as today.
- **When not turning:** pans, cursor following, the game's own moves and Reset Camera behave as today.
- **Off the map:** if turning about the cursor would put the view off the map, ticket 68's outline limit still applies.

## Acceptance

- [ ] In the game, at rest and during a long free turn from 0° to 360°, the cursor stays at the same place on screen (within a few pixels), on Almorica and the hillside town `bg000_50_c0_t00`, with the cursor near the edge of the screen. Also with the camera tilted to 45°.
- [ ] Flicks and R / T turn about the cursor too.
- [ ] Nothing earlier breaks: cursor following (41), the Bird's-eye View after a pan (43), the pan limits (47, 68), Reset Camera, the 0° view untouched at rest. The ticket records how each was checked.
- [ ] A short preview page (about 8 pictures at most, the rest as numbers) with one clip: a full turn with the cursor off-centre, before and after.
- [ ] ADR 0002's consequences and `docs/mod.md` updated.

## Comments
