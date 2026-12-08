# 69: Samples, one aspect at a time: what gets out of the way, and how

**What to build:** Sample pages from which the user picks, one aspect at a time, how the map gets out of the way of the view: what fades, how much, and when. Each page shows a single aspect, with every other aspect held fixed. The user picks one option, and the next page is built on that pick. The picks become ticket 67's spec. Nothing goes into `mod/src/`.

Asked by the user, 2026-12-07 (ticket 67's Comments have their full words): "provide samples via HTML and for me to pick a method … rather than proposing entire combinations, we provide small aspects one after another, and we can definitely determine what we definitely want." The goal behind it: "you want to see that soldier across the wall and … target or attack a soldier that's on the other side of the map".

**Blocked by:** none. Offline lane: map files and offline renders only, no game, no `mod/src/`.

**Status:** done (2026-12-07), accepted by the user

## Known from tickets 49 and 66

- **The fade is real.** The game can draw any set of the map's faces at any alpha, and a unit behind them shows through (ticket 66). So every option below is buildable. Only the look and the rule are open.
- **Hidden.** A cell is hidden when a face the camera draws lies between the cell's top (where a unit stands) and the eye. This is ticket 49's measure (`analysis/ticket49/src/vis.c`), and its pipeline already renders maps with some faces cut or faded (`*-c-*` cutaway and `*-l-*` lattice pictures). `tools/mapview/` (ticket 62, by the other session) shows any map cell by cell.
- **Ticket 49's numbers.** Taking away every occluder (K = 2) means fading about 30% of the map's tops at each turned angle, terraces included. Walls only (K = 6) leaves a quarter of the play area hidden.

## Scenes (the same on every page)

1. Almorica (`bg003_01_c0_t00`) at 180° and at 135°: the castle wall.
2. A town of houses on a slope, where nothing is a castle wall: Golyat (`bg000_01_c1_t00`) or `bg000_50`, at its worst turned angle.
3. `bg019_04` (walled yard) at 180°.
4. One floating map, e.g. `bg111_10` at 90°.
5. Any one of them at an odd free angle (e.g. 20°).

Each scene shows units as clear markers on a few cells behind the occluders, plus a cursor cell. The user's test question: can I see that soldier and pick it as a target? 0° is shown only on the page where it is the aspect being asked.

## The aspects, in this order (one page each)

1. **What fades.** Shown at one fixed, clearly visible fade (about 20%), so only the rule differs:
   - A. a large window around the cursor (a radius of a few cells);
   - B. every whole piece (wall, house, rock) that stands between the eye and the cursor's cell;
   - C. every whole piece that hides any unit;
   - D. every wall standing 6+ steps above the cells it hides (ticket 49's "walls only"), with no cursor needed;
   - E. everything that hides any cell (ticket 49's K = 2);
   - F. a cut by height: everything nearer the camera than the cursor and higher than the cursor's floor fades (a "slice", as some tactics games do);
   - G. only the map's outer rim walls (the "cube with three faces" of ticket 49's question).
   Define "a piece" from the map's shape (connected faces standing above the cells around them), with no per-map work. Say how each option treats the houses on the slope. The agent may add an option it finds better, marked as its own.
2. **How far it fades:** fully gone; an outline of the piece's edges only, if the renderer can draw one cheaply; 10%; 25%; 50%.
3. **The tops of faded pieces:** fade with the piece, or stay solid so units standing up there have a floor.
4. **While turning freely:** a frame strip from 90° to 180° through 135°, sampled every 15°, showing when pieces fade out and come back. Options: recomputed continuously with a short fade; kept from the last resting angle until the turn stops; switching only at fixed angles.
5. **At 0°:** the same rule, or no fading at exactly 0°, which is the game's own view. Show the 0° picture of each scene only here.

## How to run it

- Build the page for aspect 1, then stop and return the question with the page's path. The dispatcher relays the user's pick by message. Then build aspect 2 with that pick fixed, and so on. If a pick makes a later aspect moot, skip it and say so.
- Plain pages, black on white. Each says at the top what is tested, and that these are offline renders, not the game. Options are lettered and set side by side per scene.
- Write each pick in this ticket as it comes. At the end, write ticket 67's spec from the picks under "## Picks".

## Picks

1. **What fades (H″, user's pick 2026-12-07: "H″ is the right choice").** A piece is found from the map's shape, with nothing set per map: a cell standing 2+ steps above the map's heights opened over 3 cells (min, then max) is part of a piece, and 4-connected such cells make one piece; it fades from the lowest top beside it up. Every whole piece that hides the cursor's cell or a soldier (any of its faces between the eye and that cell's top or a soldier's height above it, 2+ steps above the cell) fades. Plain terrain (anything not a piece) never fades. Every soldier still hidden after the fade is drawn a second time over the map, without the depth test, at 35%. (Step 1b; H, which also faded the hiding terrain columns, was set aside for the cut-throughs it made in the hillside town's cliff.)

2. **How far it fades (E, 50%; user's pick 2026-12-07: "I like E better").** A faded piece is drawn at 50%, one layer (its nearest faded face only); soldiers draw after the map, so they show whole over it.

3. **What fills a faded piece (D; user's pick 2026-12-07: "D").** Where a piece's fade starts (the lowest top beside it), a flat cap closes it, drawn opaque in a dark tone like a cross-section, under the piece's own footprint; the piece's tops fade with it. The cap is drawn only while the piece fades.

4. **While turning freely (A; user's pick 2026-12-07: "yes A").** What fades is worked out again at every angle as the camera turns; each piece that starts or stops fading does so over about 0.2 s.

5. **At 0° (B; user's pick 2026-12-07: "B for Q34 since nothing should fade at 0 for that classic look of the game").** Nothing fades at exactly 0°; the faint figures are still drawn there (the user chose plain B over "B, no figures at 0°"). As soon as the camera leaves 0°, the rule applies, the pieces fading in over the same 0.2 s.

### Ticket 67's spec (from the picks above)

What ticket 67 builds in the game: the map gets out of the way of the view while the camera is turned off 0°.

- **Pieces.** Worked out once per map, from its shape alone, with nothing set per map. Take each cell's height (its uppermost top: the mesh's highest up-facing face over the cell, which is the cell record's height, +0x46, on 2,126 of 2,134 cells checked). Open the height field over a 7 × 7 square (each cell's minimum over the square around it, then the maximum of those over the same square). A cell standing 2 or more steps above its opened height belongs to a piece, and side-touching (4-connected) such cells make one piece. Walkable raised ground is not a piece (ticket 82, the user's Q48 and Q50; ticket 71's ground test): from the cells outside every piece, step onto a piece's cells, one ring of side neighbours at a time and at most 2 rings, wherever the cell's top is no higher than a neighbour already reached or outside the pieces (0.05 step of slack for rounding). A piece reached on two thirds of its cells or more is ground, whole: it never fades, like plain terrain.
- **Where a piece's fade starts.** For a piece cell beside a cell outside the piece, its fade starts at the lowest top among those outside neighbours. An inner cell takes the lowest value among its piece neighbours, ring by ring inward. Values are rounded down to a whole step. A piece's faces above that height belong to the piece; its faces below it stay drawn as now.
- **What fades.** Every whole piece that hides walkable ground from the current view fades, wherever the cursor and the units are (ticket 81, the user's Q45 and Q47; until then, the pieces hiding the cursor's cell or a unit). Walkable ground is every cell with a top. A piece hides a cell when it lies in front of at least 2 of the cell's 5 points (its middle and four points 0.3 from it diagonally, on its top): one of its faces between the point and the eye, at least 2 steps above the cell's top, not in the cell's own column. A piece doesn't fade for its own cells. The decision depends on the view alone and is worked out again only when the view changes. Plain terrain (anything not in a piece) never fades.
- **How far.** A faded piece is drawn at 50%, one layer: only its nearest face to the eye is drawn. Units draw after the map, so they show whole over a faded piece. The piece's tops fade with it.
- **Cap.** While a piece fades, it is closed where its fade starts. The cap is a copy of the piece's tops laid flat at that height, drawn opaque in a flat dark tone like a cross-section (offline: RGB 56, 52, 50 before light). It also closes the piece's sides (ticket 76, from ticket 74): for each piece cell and each side neighbour solid higher than the cell's fade start (a cell outside the piece: its top; a cell of the same piece: its own fade start), a dark wall on the shared cell edge, from the cell's fade start up to that height (no higher than the cell's own top), facing into the piece cell, drawn with the cap while the piece fades.
- **Units still hidden.** Every unit that something still hides after the fade (terrain, or a part of a piece below where its fade starts) is drawn a second time over the map, without the depth test, at 35%. Ticket 66 found the depth-test flag (`0x01`). Drawing every unit a second time this way gives the same picture, since over a seen unit the second copy shows nothing new.
- **While turning.** What fades is worked out again at every angle. Each piece that starts or stops fading does so over about 0.2 s. A piece that stops hiding walkable ground keeps fading until the view has turned 10 degrees past the angle where it last hid, in both turning directions (ticket 76, from ticket 74); nothing changes at rest, and at 0° the holds drop.
- **At 0°.** Nothing fades at exactly 0°; the 35% figures are still drawn. As soon as the camera leaves 0°, the rule applies, with the same 0.2 s fade in.
- **Preview.** Ticket 67's in-game preview must include a 0° frame with a figure (a unit hidden at 0°, drawn at 35%), so the user can say whether the figures should go at 0° too.
- **Offline reference.** `analysis/ticket69/src/fade.c` (option J with `ALPHA=0.5 CAP=2 GHOST=0.35`; `FADESET` and `HALF` for the turn) does all of the above on the map files. Its pages are `analysis/ticket69/page*/` (page, page-1b, page-2 … page-5).

## Acceptance

- [x] One page per aspect, built in order, each on the user's earlier picks.
- [x] The picks recorded under "## Picks", worded as ticket 67's spec.
- [x] Nothing in `mod/src/` or `mod/edits/`; no game run.

## Comments

- 2026-12-07, agent: aspect 1 (what fades) page built, offline: `analysis/ticket69/page/index.html` (60 pictures: 6 scenes × today, the pieces found, A–H). Tools in `analysis/ticket69/src/` (`fade.c` from ticket 49's `vis.c`; `run.py`, `page.py`). The scenes: Almorica 180° and 135°, `bg000_50_c0_t00` 200° (a town on a slope, its worst angle), `bg019_04_c4_t00` 180°, `bg111_10_c0_t00` 90°, Golyat 160° (the free angle). Option H is the agent's own (whatever hides the cursor or a soldier: the whole piece, or the hiding terrain columns); it is the only one that shows the cursor and every soldier in all six scenes, fading 10–35% of the map's tops. Waiting on the user's pick.

- 2026-12-07, user (via the dispatcher), aspect 1: picks **H**, "perfect except for" the hillside town (`bg000_50_c0_t00` at 200°): "it looks bad because both of the pieces that end up being revealed, the ones that are closest to the camera, do not show us what's surrounding them. And therefore, we have these weird cut-throughs in the map that don't really help. Maybe it would have been better in that specific instance to just not have the map transparent." (The two narrow faded slots in the front cliff, cut where plain terrain, not a piece, hides a soldier.)
- 2026-12-07, agent: step 1b page built, offline: `analysis/ticket69/page-1b/index.html` (18 pictures: the same 6 scenes, cursor and soldiers × H, H′ = only pieces fade, terrain never does, H″ = H′ plus every soldier still hidden drawn at 35% through what hides it). H″ shows every soldier in all six scenes (fully or as a figure) with no terrain cut, fading 9–35% of the tops (H: 10–35%); H′ leaves up to half the soldiers hidden. Recommended: H″. Waiting on the user's pick.

- 2026-12-07, user (via the dispatcher), step 1b: "H″ is the right choice." Recorded under Picks. No comment on the narrow raised edge on the left of the hillside town (`bg000_50_c0_t00` at 200°), which fades as a piece; kept as is, and shown close up on aspect 2's page at each level.
- 2026-12-07, agent: aspect 2 (how far it fades) page built on H″, offline: `analysis/ticket69/page-2/index.html` (the 6 scenes × A gone, B outline, C 10%, D 25%, E 50%, plus a 2× close-up of the town's left raised edge at each level). The outline is drawn from the finished picture here; in the game it would need line geometry built from the mesh (not yet shown, for ticket 67). Recommended: D (25%). Waiting on the user's pick.

- 2026-12-07, user (via the dispatcher), aspect 2: "I like E better" (50%). Recorded under Picks. A new problem, with a crop of the walled yard (`bg019_04_c4_t00` at 180°, E): "we also need to figure out what to do with the 'under tiles' not rendered. a wall becomes semi-transparent but what do we do with the tiles it was supposed to be on?" (The flat grey L-shaped strip: the backdrop seen through the wall's footprint, since nothing closes the wall where its fade starts and its own top fades too.) Aspect 3 is reshaped around it, replacing "tops fade or stay solid".
- 2026-12-07, agent: aspect 3 page built on H″ at 50%, offline: `analysis/ticket69/page-3/index.html` (the 6 scenes plus the walled yard with a soldier on its wall walk, × A nothing, B real tops solid, C a cap at the fade's start with the piece's top texture, D the same cap dark, E B and C; close-ups of the footprint, the wall-walk soldier and the town's left raised edge). The map file's cell height (cell record +0x46) equals the mesh's top on 2,126 of 2,134 cells of the five maps, so a unit on a piece stands on its real top, 2 to 18 steps above where a cap would be. Recommended: D. Waiting on the user's pick.

- 2026-12-07, user (via the dispatcher), aspect 3: "D" (a dark cap where the fade starts; tops fade with the piece). Recorded under Picks.
- 2026-12-07, agent: aspect 4 (while turning freely) page built on H″, 50%, cap D, figures at 35%, offline: `analysis/ticket69/page-4/index.html`. Strips every 15°: Almorica and the walled yard 90° to 180°, the hillside town 150° to 240°; A recomputed at every angle (0.2 s fade, a half-faded frame at each change), B kept until the turn stops, C switched every 45°. Flicker counts (Almorica / yard / town): A 4/0/7, B 2/0/3, C 4/0/6. The yard's wall is one piece faded through the whole turn. Pops: A, a 3-cell piece (165°→180°) and a 1-cell post (210°→225°) on the town fade and come back within 15°; C, five pieces switch at once at 165° on the town. B leaves Almorica's castle wall solid mid-turn (0 of 4 soldiers fully seen at 165°). Recommended: A. The offline renderer now drops the atlas's see-through texels (the town's roofs showed white jagged eaves on pages 1 to 3: a renderer flaw, not the fade). Waiting on the user's pick.

- 2026-12-07, user (via the dispatcher), aspect 4: "yes A" (recomputed at every angle, with a short fade of about 0.2 s). Recorded under Picks.
- 2026-12-07, agent: aspect 5 (at 0°) page built on all the picks, offline: `analysis/ticket69/page-5/index.html`. Each scene at 0° (today, B/C, A) with soldiers on the cells hidden at 0° today, and strips 0° to 30° every 5° on Almorica and the hillside town. At 0° few cells hide a soldier (Almorica 1, town 12, yard 5, `bg111_10` 1, Golyat 0), and the earlier pages' soldiers are nearly all seen there (4/4, 3/4, 3/4, 4/4, 4/4); under A one whole piece fades per scene for them (5 on the town; on the yard the whole wall, back walls included). Recommended: B (nothing fades at exactly 0°; the figures still show). Waiting on the user's pick; after it, ticket 67's spec goes under Picks and the ticket finishes.

- 2026-12-07, user (via the dispatcher), aspect 5: "B for Q34 since nothing should fade at 0 for that classic look of the game." Offered "B, no figures at 0°", the user kept plain B: no fading at exactly 0°, figures still drawn. Recorded under Picks.
- 2026-12-07, agent: ticket 67's spec written under Picks from the five picks. The user made every pick. Done.
