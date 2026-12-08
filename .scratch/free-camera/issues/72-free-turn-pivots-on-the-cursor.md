# 72: A free turn pivots on the cursor

**What to build:** When the player turns the camera freely (or with a flick, or R / T), the view turns around the cursor, so the cursor stays where it is on screen, as Triangle Strategy turns around what you are looking at. Today it turns around the ground point at the middle of the screen (ticket 37). With the cursor off-centre, a turn can sweep the view off the map.

Asked by the user, 2026-12-08 (dispatcher's Q38, "yes"). Found by ticket 67's agent: with the cursor off-centre, a stick turn from 130° on Almorica swept the view off the map (ticket 67, Findings).

**Blocked by:** none. Game lane: it changes `mod/src/` (the yaw pivot: `ground.c`, `keep_view.c`, `yaw.c`) and runs the game.

**Status:** done (2026-12-08), accepted by the user

## Read first

- ADR 0002's consequences, the ticket 37 part: why the pivot is a ground point, and what went wrong when it followed the game's target (cursor following at 180°, the keep-cursor-on-screen search that recursed).
- Tickets 41, 43, 47, 68: cursor following, the Bird's-eye clamp, the pan limits.
- Tickets 64, 65: free turning and the tilt.

## Decided

- **The pivot:** during a player turn (stick, flick, R / T, Tab + mouse), the pivot is the cursor's cell, at its height. When no cursor is shown, it stays as today.
- **When not turning:** pans, cursor following, the game's own moves and Reset Camera behave as today.
- **Off the map:** if turning about the cursor would put the view off the map, ticket 68's outline limit still applies.

## Acceptance

- [x] In the game, at rest and during a long free turn from 0° to 360°, the cursor stays at the same place on screen (within a few pixels), on Almorica and the hillside town `bg000_50_c0_t00`, with the cursor near the edge of the screen. Also with the camera tilted to 45°.
- [x] Flicks and R / T turn about the cursor too.
- [x] Nothing earlier breaks: cursor following (41), the Bird's-eye View after a pan (43), the pan limits (47, 68), Reset Camera, the 0° view untouched at rest. The ticket records how each was checked.
- [x] A short preview page (about 8 pictures at most, the rest as numbers) with one clip: a full turn with the cursor off-centre, before and after.
- [x] ADR 0002's consequences and `docs/mod.md` updated.

## What was built

- `mod/src/ground.c`: a player's turn is about the cursor. Each frame of the turn is the turn about the middle of the screen as before (ticket 37's ground pivot) plus a slide of the battle camera itself that carries the middle round the vertical through the cursor's cell: the middle q goes to c + Y(dθ)(q − c), and eye and target (with their copies `+0x10`, `+0x20`, `+0xb0`) move by that, along the plane square to the forward, as a left-stick pan moves them. The two together are the old turned view turned about the cursor's vertical, so the cursor keeps its place exactly; the pivot is then a ground pivot after a pan, which pans, cursor following and Reset Camera already know. Only with the camera at rest (mode 0), the battle camera wholly the frame's view, and no pan, tilt or game move that frame. The cursor's cell comes from the battle object (fade.c's pattern, scanned again in `ground_install`), its height from a ray down the map mesh; with no cursor on the map the turn stays about the middle. The cursor is read again each frame, so a cursor that moves during a turn becomes the new centre with no jump.
- `mod/src/keep_view.c`: `keep_view_turn_outline`, ticket 68's outline rule for the slide (the middle stops at the map's edge; one already off may come closer or keep its distance), logged as `keep view: turn about the cursor held at the map's outline ...`.
- `mod/src/camera_mode.c`: Free Turn steps, Quarter Turns and flicks (stick, R / T, mouse) note a player's turn; Reset Camera notes that it isn't one. `yaw.c` tells `ground_frame` whether the frame's view is the battle camera's, wholly turned. `dllmain.c` calls `ground_install`.
- Docs: ADR 0002's consequences (the one place the mod writes the game's camera, and why), `docs/mod.md` (Camera Mode, the log lines).

## Findings

- **The pivot can't simply be the cursor's cell.** Turning the game's view about any fixed point keeps that point where the 0° view shows it. At 0° the view must be the game's own (the ticket's "0° untouched"), so a cursor resting anywhere else on screen (after a pan or a cursor move on a turned view) would jump to its 0° place when a turn began. So the mod slides the game's camera instead, as a pan does; this is the first time the mod writes the game's camera (ADR 0002 updated). Offline first: `analysis/ticket72/orbit_sim.py` (the same rotation and slide as yaw.c and ground.c) keeps the cursor to 1e-11 px over 560 one-degree steps, tilted or not, from 0° or 130°.
- **Reset Camera after a turn** turns back to 0° over where the turned view looks (ticket 37's rule), which is now where the game's camera really is: not the place the battle started from. As before, the game's next own move (next unit, cursor past the edge) re-centres.
- **The outline limit and the cursor near the map's side.** With the cursor 2 cells from Almorica's west side and 6 units off the middle, the middle would swing off the map for part of a full turn; the slide stops at the map's edge there and the cursor slides (50 px, between 254° and 220°), then holds again. As the ticket decided. On Almorica (about 24 × 17 cells) this happens whenever the cursor sits near the screen's edge and near the map's side; the hillside town's 387° turn with the cursor near the screen's left edge never reached it.

## Checks (2026-12-08)

Build: mod 0.1.0, `analysis/ticket72/dinput8-tested.dll` (sha256 62b9a8f43c8bc6ce...), built from commit 5d350c5 plus this ticket's files (reproduced byte for byte); it includes ticket 70 (31f4367), not ticket 60's later `hidden_sides.c` change (4526a03, sky maps' feet only, no effect on these maps). The first run's bytes (`dinput8-run1.dll`) differed only in the turn window (4 frames, now 15), the log's angle wrap and not re-reading the cursor mid-turn; the rows marked (1) are from it. The before clip: the same source without this ticket (`dinput8-before.dll`, 4526a03). The user's `mod/edits/` exported by `make install`. Save 001, muted; four runs (Almorica twice, Almorica with the before build, the hillside town swapped in for Almorica's two map files as ticket 67 did). The cursor's place on screen: `analysis/ticket72/track.py` (the cursor's cell from the battle object, its top's height from the mod's log, the game's frame matrix `0xce1bf0`; checked: the game's target projects to exactly (960, 540) at 0°), about 250 samples a second, while `analysis/ticket72/turn.sh` plays the pad. The before/after scene: cursor (12, 8), the camera set from `analysis/ticket72/scene-camera.txt` (`scene.py`), so both runs start at the same pixel (404.0, 477.1).

| Turn | Map | Angles | Cursor's largest move on screen (1080p px) |
|---|---|---|---|
| Stick full right 3.3 s, cursor near the left edge, **before** | Almorica | 0 → 340 (380°) | 1209 |
| The same, after | Almorica | 0 → 330 (390°) | 0.0 |
| Stick, tilted 45° | Almorica | 0 → 34 (394°) | 0.0 |
| Four flicks, one chained | Almorica | 34 → 270 | 0.0 |
| R, T, T | Almorica | 270 → 180 | 0.0 |
| Tab + mouse | Almorica | 180 → 30 | 0.0 |
| (1) Cursor moved 3 cells at 90°, then a stick turn | Almorica | 90 → 322 | 0.0 |
| (1) Bird's-eye View, T twice | Almorica | 90 → 270 | 0.0 |
| Stick, cursor near the left edge | hillside town | 0 → 333 (387°) | 0.0 |
| Stick, tilted 45° | hillside town | 333 → 7 (394°) | 0.0 |
| Cursor moved at 7° (the game's camera followed it), then a stick turn | hillside town | 7 → 227 | 0.0 |
| (1) Stick, cursor at (14, 12), 2 cells from the map's west side | Almorica | 0 → 342 (378°) | 50 (held at the map's outline 254° to 220°) |

Earlier tickets:

| Check | How | Result |
|---|---|---|
| Pan limits (47, 68) | Ticket 68's `pan.sh` with the pan trace: 135 up, 315 up, 90 up, 180 down, 225 left, 270 right, and 135 up tilted 45 | The middle's line of sight ends 0.00, 0.01, 0.01, 0.02, 0.00, 0.01, 0.01 from the terrain: ticket 68's figures (`analysis/ticket72/pans.txt`) |
| A pan right after a turn about the cursor | Stick turn, then the left stick 2.5 s up, then right | 0.01 and 0.01 from the terrain |
| (1) Cursor following (41) | At 180°, 36 cursor steps round the castle | The camera followed 11 times, the view on the map, the cursor on screen (`t72-follow180.png`) |
| (1) Bird's-eye View after a pan (43) | At 90°, pan up, step into the left Bird's-eye View and back | The map fills the screen both ways (`t72-birds90.png`, `t72-birds90-back.png`) |
| (1) Reset Camera, 0° at rest | F after turns | 0°; the game's target projects to (960.00, 540.00): the game's own view (the mod passes View build through untouched at 0°, as before) |
| Frame rate | The fade's frame counter | 60.0 at rest, 60.1 during a full stick turn |

Logs: `analysis/ticket72/mod-run1.log`, `mod-run2.log` (per-frame pan trace lines taken out), `mod-run3-before.log`, `mod-run4-town.log`. Numbers per sample: `analysis/ticket72/*.csv`.

**State left:** the game stopped (I started all four runs; `tor.sh status` said not running before each). The game folder as found: no DLL, no edits folder, `tor-free-camera.ini` and `.log` put back (`analysis/ticket72/found/`), Almorica's two map files put back from `analysis/ticket72/bg-backup/` (hashes match `found/state.txt`). Saves unchanged (`analysis/ticket72/saves-before.sha256`, `saves-after.sha256`). `mod/edits/` only read. Disk: 83 GB free throughout.

## Pictures

- The clip, before | after side by side: `analysis/ticket72/page/turn-before-after.mp4` (from `analysis/harness/t72-before.mp4`, `t72-after.mp4`).
- At rest, R key, cursor boxed in red: `analysis/ticket72/page/t72-before-180.jpg`, `t72-after-180.jpg`, `t72-before-090.jpg`, `t72-after-090.jpg`, start `t72-before-000.jpg` (full size: `analysis/harness/t72-*.png`).
- Hillside town after a 387° turn: `analysis/ticket72/page/t72-town-after.jpg`; Almorica tilted 45° after a 394° turn: `t72-after-tilt45.jpg`.
- Also: `analysis/harness/t72-town-360.mp4` (the town's turn), `t72-turnpan-up.png`, `t72-turnpan-right.png`, `t72-p-*.png` (the pans).

## For the user's review

- Preview: https://claude.ai/artifact/UR82EwxiQaMSuuTAjyLdAW (files in `analysis/ticket72/page/`). The clip first.
- In the game: on Denam's turn, press B for the free cursor, walk the cursor toward a side of the screen, then hold L2 and push the right stick (or tap R / T, or flick): the cursor stays put and the map turns round it. Then pan, move the cursor and turn again from that angle. Try it with the cursor near the map's side too, where the view stops at the map's edge.
- One behaviour to judge: after a turn, Reset Camera (L3 / F) comes back to 0° over where you were looking, since the game's camera itself has moved there.

## Comments

- 2026-12-08, the user: "yes to Q40, 72 accepted". Q40 (dispatcher): after a turn, Reset Camera returns to 0° over the spot being looked at, not over the battle's starting spot. Kept as built.
