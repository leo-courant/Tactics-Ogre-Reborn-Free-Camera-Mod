# Walls and houses fade as whole Pieces, drawn with the game's own render commands

In a turned view, every Piece (a wall, tower or house found from the map's shape) that hides the cursor's cell or a unit is drawn half-transparent, one layer deep, with a dark cap where its fade starts. A unit still hidden after that is drawn a second time, faint, over everything (a Figure). Plain terrain never fades, and nothing fades at exactly 0°. This is ADR 0007's "see-through window", as the user picked it step by step in ticket 69 and ticket 67 built it.

Decided by the user on 2026-12-07, in ticket 69's five picks (H″, E, D, A, B). Built and checked in the game in ticket 67 on 2026-12-08.

## Why

- **The picture says what matters.** Triangle Strategy fades what stands in front of the cursor. A window cut around the cursor (the first idea) leaves slots in walls and cliffs. On the hillside town the user rejected those cut-throughs: "we have these weird cut-throughs in the map that don't really help" (ticket 69). Fading whole Pieces keeps the map readable, and plain terrain stays solid.
- **Nothing per map.** Pieces come from the map's shape alone: each cell's uppermost top, opened over 7 × 7 cells, and the cells 2 or more steps above that. The same rule finds Almorica's castle (9 Pieces), the walled yard's walls (3), the town's houses (26) and the floating ruin's towers (10). No list to keep, and the user paints nothing for it.
- **The game's own render commands.** Ticket 66 found the commands the game records for a draw (flags push/set/pop, Color). A faded Piece is drawn through those, after the rest of the map, with depth writes off (flag 0x01), so units drawn after the map show whole over it, and with the depth test on (flag 0x02), so solid map in front of it still hides it (ticket 73; ticket 67 first cleared 0x02, taken for depth writes). No Direct3D 11 hook ([ADR 0003](0003-hidden-sides-generated-from-the-loaded-map.md)).
- **One layer.** Only the faded faces nearest the eye are drawn, so two walls behind each other don't add up to a near-solid block, and 50% looks like 50%.
- **Figures cost nothing in the picture.** Drawing a seen unit a second time at 35% over itself changes nothing, so the test for "still hidden" can be a cheap one.

## Considered options

- **A window around the cursor, or fading the hiding terrain columns (ticket 69, options A to H):** cut slots into walls and cliffs. Rejected by the user for H″.
- **Fading to 0%, 10%, 25%, or an outline:** the user picked 50% (E).
- **The faded Piece's footprint left open, or its tops kept solid:** the user picked a dark cap where the fade starts (D).
- **Deciding only when the turn stops, or every 45°:** the user picked recomputing at every angle with a 0.2 s fade (A).
- **Fading at 0° too:** the user picked nothing fading at exactly 0°, for the game's classic look, with Figures still drawn (B).
- **A screen-door (dither) instead of blending:** not needed. The game's blending works on the map's draw.

## Consequences

- **Cost.** The decision runs on frames where the view or the cursor moves (about 1 to 2.5 ms, a ray grid over the faces the view draws), and is cached at rest. No frame drop in the tests (60 fps at rest and while turning, fade on or off).
- **A unit's draw sets its own depth state.** The unit's draw records the depth compare itself (record `0x1f`, 2 = less), so clearing the depth test (flag `0x02`) before it does nothing: the unit sets it again. A Figure's second draw has its records edited after the game writes them (compare 8 = always, no depth writes), and the compare is put back after.
- **The Piece rule can misjudge a map.** A raised edge or a narrow post may be a Piece, and a low wall isn't one. That follows the rule, not a per-map list. If a map needs it, a later ticket can add a painted override in the editor.
- **Checks.** A turned view's pictures now come in pairs (fade on and off, `tools/memscan/fade.py on=0`).
