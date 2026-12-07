# 58: Hidden Sides lost the maps' silhouette: break it down in a grilling session

**What to do:** Run the `grilling` skill with the user, in its own session with a fresh context, on the Hidden Sides of the turned views, starting over. Nothing is built in that session and nothing is fixed straight away: the session narrows down what the problem really is and finds a better way to approach it. Its end result, once the user confirms the shared understanding, is new tickets (and an ADR if it changes [ADR 0003](../../../docs/adr/0003-hidden-sides-generated-from-the-loaded-map.md)).

Asked by the user, 2026-12-07: "For the sky maps, I would also like to bring it out, not treat it as complete, and give it the same treatment as the fading walls. So that means going over from the start while still keeping all the notes that we kind of had, simply because I'm not satisfied with the result, where I understand that we reached a satisfactory minimum where we blocked out everything, but a lot of the maps have lost their relief, in French, their silhouette, which makes them very attractive. Especially these sky maps where they looked like crumbling islands, and they got reduced to these large cubic brutalist maps, and they've lost a lot of their charm because of this. I'm wondering whether the interview process can really narrow down what the issue is, and rather than giving it to an agent that can fix it immediately, it can figure a way out to do this better."

**Blocked by:** nothing

**Status:** ready-for-human (2026-12-07): the user opens a new session and runs the grilling there

## What "starting over" keeps

Starting over means the question, not the files: the generator in the mod stays as it is until the interview's tickets replace it, and **the user's painted maps in `mod/edits/` are never deleted, overwritten or rewritten**. Every earlier ticket stays as notes. The ones that shaped today's look, oldest first:

- 05, 13, 14: the first Hidden Sides (render look, terrain, structures). [ADR 0003](../../../docs/adr/0003-hidden-sides-generated-from-the-loaded-map.md): generated from the loaded map at runtime.
- 16, 32: textures of the new sides. 19, 24, 42, 48: the paint editor (`make editor`); 48 adds hand-cut `base` lines for a floating map's bottom.
- 28, 29: a floating map's hanging walls had gaps; the user chose to close the skirt; every wall piece is kept.
- 26, 27, 31: house backs, hip roofs, chimneys.
- 34 (rounds 1 to 8): floating maps open under their front fringe when turned; round 8 gave each island a flat base. 50: the bg021 sky ruins got the same flat base.
- 36: holes in the game's own mesh are left alone ("where shapes actually don't have geometry then leave it").
- 46: half-transparent tiles higher up the new walls; `open_foot`.
- 53, 54, 55: the user saw the flat base in the game and prefers the Default View's climbing bottom. 55's proposal (bottom follows the game's own depth, no flat base) is offline only, not reviewed, and is held as one of this interview's notes: `.scratch/free-camera/issues/55-turned-sides-look-like-the-default-view.md`, page https://claude.ai/artifact/6Zt9MpPEB6nRTvoxpjzhaB.
- 49: what the turned views hide (back walls, terraces), measured over 266 maps.

## The user's standing rules that bear on it

- Textures are the user's to paint; the crumbling rock fringe along a floating map's bottom is liked. Geometry is the mod's.
- No manual per-map steps; the user paints by hand, but the generator must give every map a good start on its own.
- The 0° view never needs checking: it is the game's own and the reference for what "good" looks like. Checks and pictures cover the turned views.
- One proposal, self-checked; HTML previews with plain styling, saying at the top what is tested.

## Linked

- Ticket 57 (the free camera: free turning, seeing through walls) is the other interview. A see-through window would change what the Hidden Sides must hide, so each interview should know the other's outcome if it is already settled.

## Starting prompt for the new session

> /grilling Hidden Sides and the maps' silhouette, ticket 58: `.scratch/free-camera/issues/58-hidden-sides-silhouette-grilling.md`. Read it whole first, then interview me.

## Comments
