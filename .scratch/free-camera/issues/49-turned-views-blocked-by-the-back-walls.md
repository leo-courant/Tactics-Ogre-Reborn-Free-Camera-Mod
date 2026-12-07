# 49: Turned views are blocked by the map's back walls: brainstorm what to do

**What to build:** A brainstorm with previews, ending in one recommendation: how a turned view (90°, 180°, 270°) can show the play area as well as the game's own views do, when the map was designed to be seen only from the front.

Asked by the user, 2026-12-07: "Some of the maps, or a large majority, are designed to only work in those two camera angles that are default, the bird's eye view one and the default isometric. The problem is if we default to the 90-degree angles, 0, 90, 270, 180, then the issue is that we're always turning the camera in the non-default isometric angles to angles that are just completely blocked by the back wall. Like a cube where you only keep 3 connecting faces. Add a ticket to brainstorm this, whether we want to make some walls, these exterior ones, transparent when we rotate the camera to these angles, or if we want to opt with a way to make the sprites work while going at atypical angles that they're not originally drawn to be for. For example, when we freehold the camera at a degree that's between the default isometric and the bird's eye view. Perhaps by putting those sprites over 3D models themselves, or finding some other cheats to make this work."

**Blocked by:** none. Previews first, the user decides.

**Status:** done (2026-12-07), accepted by the user: the tilt is built in ticket 51

## The problem as the dispatcher reads it

- The game's maps are built to be seen from one side: the default isometric view (Yaw 0°) and the Bird's-eye View. Tall walls stand along the back edges, where they frame the map without hiding it.
- Turned by a Quarter Turn, those back walls come to the front and hide the play area: like a cube that keeps only three faces, now seen from the side of the faces it keeps. Hidden Sides (ADR 0003, tickets 29, 34) closes the open sides, which makes the map whole but can make this worse.
- The camera only turns in Quarter Turns (ADR 0005) because unit sprites are drawn for four facings only; free angles were dropped for that reason.

## Directions to weigh (the user's, and any better ones found)

1. **See-through walls on turned views:** fade, cut away or hide the walls that stand between the camera and the play area when turned (the outer walls, or anything above a height in front of the cursor or the acting unit). Which walls, how decided per map without per-map work (see memory: no manual per-map steps), how it looks.
2. **Sprites that work at other angles:** let the camera rest at angles the sprites weren't drawn for, e.g. a pitch between the default isometric and the Bird's-eye View, or a Yaw between Quarter Angles. Ideas: put sprites on 3D stand-ins, billboarding tricks, picking the nearest drawn facing, other cheats. What it would take, and how it would look.
3. ~~Anything else~~ dropped by the user (see Comments): only directions 1 and 2. Within direction 2, any easier way to make the sprites work at any angle counts.

## Acceptance

- [x] Each direction written up in this ticket: what it is, how it would be built in this mod (with the game's code and data it depends on, from the docs and the code), cost, risks, and what it looks like
- [x] Measured, not guessed: on a set of maps (ground and floating, include Almorica), how much of the play area (top faces where units can stand) is hidden at each Quarter Angle today, against 0°
- [x] Offline previews (the editor's renderer or ticket 34's pipeline) of the leading directions on a few maps, at the turned angles; plain page, statement at the top of what is tested
- [x] One recommendation, and the question for the user, at the end
- [x] Nothing built into `mod/src/`; no game run (other tickets hold the game)

## Findings (2026-12-07, offline)

Nothing in `mod/src/` or `mod/edits/` was touched and the game was not run. Work files are in `analysis/ticket49/` (gitignored, like every `analysis/` folder).

### The measure

- **What is counted:** every grid cell's uppermost top face, from the game's own up-facing triangles (slopes included), sampled on a 4 × 4 grid: the place a unit stands. A sample is hidden when a face the camera draws lies between it and the camera: back faces culled as in the game, the map's cut-out texels see-through except on tops.
- **The scene:** the game's mesh plus the Hidden Sides of `mod/src/hidden_sides.c` at commit `e8ab14a` (copied into the work folder and built there, so ticket 46's changes in progress don't touch it). Yaw 0 draws what the mod draws at 0°; the turned views draw the turned set, with ticket 34's hide list. The camera is the game's: orthographic, 30° down, Quarter Angles as in ticket 34's checker (90° and 270° labels checked against the in-game captures `t45-a-090/180/270.png`: the castle is on the right at 180°, on the left at 270°).
- **The maps:** every battle map, one per distinct geometry: 266 (251 ground, 15 floating). The editor's `not-battles.txt` and the story rooms are left out. The numbers are a share of the samples, averaged over the maps (each map counts once).
- **Tool:** `analysis/ticket49/src/vis.c` (built with `zig cc` into `build/vis`); `tools/prep.py` dumps the meshes and cut-out masks, `tools/one.sh MAP` measures one map, `tools/summary.py` makes the tables (`summary.txt`), `tools/pics.sh` the pictures.

### Today: how much the turned views hide

| | all 266 | ground 251 | floating 15 |
|---|---|---|---|
| Default View, 0° | 11.1% | 11.1% | 11.2% |
| Quarter Angles 90/180/270, mean | 40.8% | 41.2% | 33.9% |
| Worst of the three | 56.3% | 56.8% | 47.5% |
| of it, behind a wall (something 6+ steps above the top) | 36.6% | 37.1% | 28.7% |

- 250 of the 266 maps hide at least 10 points more at their worst Quarter Angle than at 0°.
- Two causes, both measured: **walls** (castles, cliffs, the map's raised back edge: 6+ steps above the top they hide) account for about two thirds of the worst angle; the rest is **terraces**. The maps rise toward their back, so seen from behind each terrace hides the lower one past it. At 0° nothing hides behind a wall (wall share 0 on Almorica).
- Named maps (hidden %, 0° / 90° / 180° / 270°): Almorica 11.6 / 16.9 / 57.0 / 50.9; Golyat 10.0 / 19.6 / 50.8 / 31.1; `bg019_04` (walled yard) 4.8 / 43.2 / 81.5 / 45.9; `bg011_01` 6.7 / 37.2 / 82.7 / 48.7; floating `bg111_02` 12.4 / 26.3 / 50.6 / 33.5, `bg111_05` 7.8 / 14.5 / 32.8 / 21.2, `bg111_10` 8.1 / 62.8 / 69.9 / 17.5. (`bg022_01` is a flat round arena: 0% at every angle.)

### Direction 1: see-through walls on turned views

**What was tried (one rule, derived from the mesh, no per-map step):** at each Quarter Angle, every column (grid cell) whose faces hide a top standing at least K steps lower is cut at the whole step where the sight line from that top enters it. No cut column stands more than 4 steps above a cut neighbour (otherwise pieces float). The cut part is then either removed with a cap and the cut's own walls (a cutaway, drawn in flat slate), or drawn see-through (a fade). K = 2 takes every occluder; K = 6 only walls.

| hidden, mean over the 3 turned angles (worst) | all | ground | floating |
|---|---|---|---|
| today | 40.8 (56.3) | 41.2 (56.8) | 33.9 (47.5) |
| K = 2, every occluder | **10.1 (11.8)** | 10.2 (11.8) | 9.3 (11.0) |
| K = 6, walls only | 25.4 (30.2) | 25.6 (30.5) | 22.0 (25.5) |

- **It recovers everything only by changing the play area itself.** K = 2 brings the turned views back to the Default View's level, but only by cutting 30% of the map's tops at each turned angle (ground and floating alike): terraces, not only walls. Cut away, a unit standing there floats above the cap; faded, it stands on a ghost. Almorica at 180°: 115 of 382 tops cut. Walls only (K = 6) still changes 16% of the tops (mostly the walls' own tops) and leaves a quarter of the map hidden.
- **How it would be built:** the hook already draws a turned view without some of the game's triangles (ticket 34's hide list) and adds the mod's own. Direction 1 needs a hide set per Quarter Angle (three, not one), switched at the turn's halfway point, and new geometry: caps and cut walls (like ticket 34's lids and front faces), or a lattice copy of the faded faces. A fade proper needs the map's draw to blend. Whether it can is not known: all that is known is that it cuts texels out (ticket 34), and finding out needs the game. If it can't, a blend state for the mod's own draws would mean reaching into Direct3D 11, which ADR 0003 kept out of. Without blending, a fade can only be a lattice: the faded faces drawn as a checker of 1/8-cell squares, half of them left out (`*-l-*` pictures). A cursor-local version (only what hides the cursor and the acting unit, as Triangle Strategy or Disgaea do) needs this every time the cursor moves.
- **Cost:** large. Generator work per angle, three hide sets, either caps (and units floating over them: the units would need lowering too, with their shadows, cursor hand and AT label) or a lattice of new geometry, plus the 0.3 s turn.
- **Looks:** cutaway: a dollhouse with slate cuts across a third of the terrain. Lattice: a screen-door over the near half of the map. Both in the pictures.

### Direction 2: sprites at other angles

- **The tilt needs no sprite work: the game already does it.**
  - The game builds the billboard axes every frame from the view's own tilt (`0x28b96a`–`0x28b9e8`, read in ticket 34's disassembly `analysis/ticket34/build/tor-dis.txt`). It takes the angle between the view and the ground (clamped), then scales the "up" and "toward the eye" axes by its cosine and sine before writing them (`0xce25e0`, `0xce2600`).
  - That is why the Bird's-eye View (84.3° down) shows the same frames as the Default View, upright and full height (`analysis/harness/t15a-bev000.png`).
  - The game's own view step passes through every tilt from 30° to 84° and every yaw from 0 to 45° in 0.3 s, and the units stay upright and on their cells in mid-step (frames of `analysis/harness/t08-game-step.mp4` at 1.13 s and 2.73 s: `analysis/ticket49/page/img/step-1.13.jpg`, `step-2.73.jpg`).
  - So a camera resting at any tilt between the Default View and the Bird's-eye View shows the sprites as the game would.
- **What a tilt recovers** (hidden, mean over 90/180/270, worst in brackets; the Default View at 30° hides 11.1%):

  | tilt | 0° | turned, all 266 | ground | floating |
  |---|---|---|---|---|
  | 30° (today) | 11.1 | 40.8 (56.3) | 41.2 (56.8) | 33.9 (47.5) |
  | 45° | 6.7 | 28.1 (39.5) | 28.4 (39.9) | 22.0 (31.7) |
  | 60° | 5.3 | 19.7 (27.1) | 20.0 (27.5) | 15.4 (21.0) |
  | **70°** | 2.2 | **10.9 (15.4)** | 11.1 (15.7) | 7.4 (10.8) |
  | 84.3° (Bird's-eye) | | (3.5) | (3.6) | (2.4) |

  At 70° the turned views hide as much as the Default View does today, on ground and floating maps alike, with height still visible. Almorica 180°: 57.0 → 13.4; `bg019_04` 180°: 81.5 → 25.5; `bg111_10` 90°: 62.8 → 17.0. Nothing in the map changes and nothing floats.
- **Yaw between the Quarter Angles is where sprites would need help, and it doesn't help.** The four diagonals hide 28.9% on average: beside 0° (45°, 315°) 10.6%, beside 180° (135°, 225°) 47.2%. The cheap trick exists (the nearest drawn facing: the game itself shows the Default View's frames 45° off in its Bird's-eye View, and ADR 0004 already picks the nearest facing during a turn), but there is nothing to gain from it here. 3D stand-ins for the sprites (a model per class, or cards turning with the camera) would cost far more than anything else in this mod, for no gain in what can be seen.
- **How it would be built:** in the View build hook (ADR 0002), the turned copy of the camera is also tilted: the eye is turned about the horizontal axis through the pivot, at the same distance (the depth of field stays as set). The game's picking, billboards and keep-on-screen code all go through View build, as they do for the yaw. To check when built:
  - `ground.c`'s pivot and `keep_view.c`'s corrections are written for the stock 30°;
  - the placement vector (ticket 15) is (0, 0, 0) at 30° but (0.145, 0, 0) in the game's own Bird's-eye View;
  - the Bird's-eye clamp (ticket 43);
  - the screen holds fewer cells front to back: 25 at 30°, 13.4 at 70° (the game's far zoom gives some back);
  - an input to hold it: in Camera Mode the camera stick's up/down is the game's zoom today.
- **Cost:** small next to direction 1: one more rotation where the yaw is applied, an input, Reset Camera puts it back, and the checks above in the game. No per-map work, no new geometry.

### This is what I propose

**Direction 2, as the tilt you named: the camera can rest at any tilt between the Default View (30°) and the Bird's-eye View (84°), held by the player, at every Quarter Angle.** No sprite work is needed (the game's own billboards follow the tilt). Free yaw is left out: it is the only part that would need a sprite trick, and it would not show more of the map.

Why, with the numbers:
- At 70° the turned views hide 10.9% of the play area, against 11.1% for the Default View today (40.8% at 30°), over all 266 battle maps. The player can go further up to the Bird's-eye tilt (3.5%) or stay low for the classic look.
- Direction 1 reaches the same level (10.1%) only by cutting or fading 30% of the map's tops at every turned angle, which floats or ghosts the units standing there. Cut only at the walls, it still hides 25%. And it needs per-angle geometry and a fade the renderer can't blend.
- Nothing per map, nothing in `mod/edits/`, no change at 0° until the player tilts.

### Pictures

- Page (plain, private): https://claude.ai/artifact/M3FvDJ8KHwjb4HvdxnSg86 ("Ticket 49: turned views and back walls"); source `analysis/ticket49/page/index.html`, built by `tools/page.py`.
- Pictures: `analysis/ticket49/page/img/MAP-VIEW-kK.jpg`, 960 × 540, red dots on the tops the camera can't see. VIEW is `0`, `180` (today), `180c` (cutaway, K = 2), `180l` (lattice, K = 2 or 6), `180_45`, `180_60`, `180_70`, `180_84.3` (tilts). Maps: Almorica 180° and 270°, Golyat 180°, `bg019_04` 180°, `bg111_02` 180°, `bg111_10` 90°.
- In-game evidence: `step-1.13.jpg`, `step-2.73.jpg` (the game's view step), `bev.jpg` (`t15a-bev000.png`).

### Question for the user

Do you want the tilt (any angle between the Default View and the Bird's-eye View, held by you at every Quarter Angle) built? If so, which control holds it: the camera stick's up/down in Camera Mode (the game's zoom today, which would then move elsewhere), or two more keys and buttons?

## Comments

- 2026-12-07, the user, on the dispatcher's summary ("anything cheaper it finds, such as a steeper camera when turned"): "By anything cheaper it finds, I mean an easier way to get the sprites to work at any angle. I do not want to consider any other alternative than these two options." Only direction 1 (see-through walls) and direction 2 (sprites at any angle, including easier tricks for it) are in scope.
- 2026-12-07, agent: brainstorm done offline (Findings above). Proposal: direction 2, a tilt held by the player between the Default View and the Bird's-eye View at every Quarter Angle; sprites need no work. At 70° the turned views hide 10.9% of the play area against 11.1% for today's Default View (40.8% turned today), over 266 battle maps. Page: https://claude.ai/artifact/M3FvDJ8KHwjb4HvdxnSg86
- 2026-12-07, the user: "build the tilt as you recommend". Direction 2 (tilt) chosen, with the dispatcher's controls: Camera Mode right stick up/down tilts, zoom moves to the D-pad up/down; hold Tab + mouse up/down tilts, the wheel still zooms; Reset Camera also resets the tilt. Built in ticket 51.

- 2026-12-07: the tilt built from this ticket (51) was removed by the user before it finished; the camera question (free turning, seeing through walls, tilt) goes to a grilling session first.
