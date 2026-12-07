# 58: Hidden Sides lost the maps' silhouette: break it down in a grilling session

**What to do:** Run the `grilling` skill with the user, in its own session with a fresh context, on the Hidden Sides of the turned views, starting over. Nothing is built in that session and nothing is fixed straight away: the session narrows down what the problem really is and finds a better way to approach it. Its end result, once the user confirms the shared understanding, is new tickets (and an ADR if it changes [ADR 0003](../../../docs/adr/0003-hidden-sides-generated-from-the-loaded-map.md)).

Asked by the user, 2026-12-07: "For the sky maps, I would also like to bring it out, not treat it as complete, and give it the same treatment as the fading walls. So that means going over from the start while still keeping all the notes that we kind of had, simply because I'm not satisfied with the result, where I understand that we reached a satisfactory minimum where we blocked out everything, but a lot of the maps have lost their relief, in French, their silhouette, which makes them very attractive. Especially these sky maps where they looked like crumbling islands, and they got reduced to these large cubic brutalist maps, and they've lost a lot of their charm because of this. I'm wondering whether the interview process can really narrow down what the issue is, and rather than giving it to an agent that can fix it immediately, it can figure a way out to do this better."

**Blocked by:** nothing

**Status:** done (2026-12-07): interview held; the user confirmed the shared understanding. Tickets 59 to 63, ADR 0006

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

## Outcome (2026-12-07, confirmed by the user)

**The problem:** every check of ticket 34 counted sky inside the outline as a fault. Filling under the islands always lowered that count, and nothing measured the shape, so the maps became blocks. The sky maps' charm is the "floating staircase": high parts hang a limited depth, with sky under them ([ADR 0006](../../../docs/adr/0006-sky-maps-floating-staircase-shaped-by-hand.md)).

**What was decided:**
- **Scope:** `bg111_01` to `bg111_12` only. `bg111_13`, the `bg021` ruins and `bg022_01` stay as they are.
- **What good means:** each turned side looks the way the game draws its own sides at 0° on that map.
- **What counts as a fault:** sky seen past or under the island is wanted. Sky through something that should be solid is a fault, and so is a face with nothing behind it.
- **The starting shape:** variant C of the pictures. Each column hangs the map's usual depth under its own top; the flat base goes, in one step.
- **The foot:** the game's crumbling tile at each column's foot, with nothing filled in behind the rock points.
- **Finishing:** the user shapes each map by hand in the editor's Base tool, which learns to cut the game's own sides on turned views and to deepen columns. No pink overlay. The user's screenshots are the record of what to correct on `bg111_10`, `_07` and `_02`, and the user redoes those marks in the editor.
- **The user's saved files:** never touched. `bg111_10`'s 40 cuts stay in its file.

**Tickets:**
- 59: the sky maps start as a floating staircase (mod).
- 60: the Base tool cuts the game's own sides and deepens columns.
- 61: the user shapes the 12 maps (ready-for-human).
- 62: a tool for agents to see the maps cell by cell.
- 63: rounded towers get square backs (needs-triage).
- 55 is closed as replaced.

**Ground maps (handed to ticket 57):**
- An agent measured 246 ground maps: their bottoms at 0° are already flat, at the lowest point (all but `bg112_01`).
- What they lose when turned is their terraces. The high back edge comes to the front as one sheer wall: the median outer side hangs 4 steps at 0° and 21 steps turned. Examples are `bg001_01` and `bg120_05`.
- This is the maps' own layout: only cutting away or fading that wall (ticket 57) can bring the terraces back.
- Work and pictures: `analysis/ticket58/` (`table.tsv`, `*-0-vs-turned.jpg`). A comment goes into ticket 57 once its session has finished with the file.

**Work files:** `analysis/ticket58/` (ground-map measure), `analysis/ticket58/vis/` (the A/B/C pictures, page https://claude.ai/artifact/4gwDuBeRRAfY4A4bhcrj5e), `analysis/ticket58/user/` (the user's cards and picks).

## Comments

- 2026-12-07, from ticket 57's interview (settled): the camera turns freely again (ADR 0007), so turned views can rest at the diagonals too. A see-through window will open whatever hides the cursor's cell (ticket 67). It works on whatever the map draws, so it does not depend on how Hidden Sides are generated. Everywhere else stays solid, so Hidden Sides still have to close every map's back. Checks now cover 45°, 135°, 225°, 315° as well as 90°, 180°, 270°.
