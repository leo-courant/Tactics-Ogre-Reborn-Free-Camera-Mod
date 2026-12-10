# The battle camera in the game's code

Where the game keeps its battle camera and which code moves it, found in ticket 04 (2026-11-27) on the stock Steam exe. Addresses are RVAs: add the exe's load address (Wine uses its preferred base, `0x140000000`). They hold for this build only. The mod finds code by the byte patterns at the end, never by these numbers ([ADR 0001](adr/0001-stock-exe-runtime-mod.md)). The analysis tools are described in [How it was found](#how-it-was-found).

## In one paragraph

The game's camera is an orthographic look-at camera. Each Preset View is one entry in a small table of view directions. When the game places the camera, it takes the point to look at (normally the cursor), picks the table entry for the current view, and puts the eye on the far side of that point along that direction. Yaw is never stored as an angle: it is implied by the eye's position around the target. So the game's camera can turn to any Yaw by changing the direction it is given, and the game then turns its own camera, animation and cursor-follow included (shown below).

## Data

### The camera object: a global at RVA `0xce1c30`

The first of five camera objects in the exe's `.data`, `0x1f0` bytes apart (ticket 06). Each frame, the frame camera function `0x28b700` uses the last one whose byte `+0x18f` is set. This first one is the battle camera: every caller of View build in the battle camera code passes it by address.

What each slot is for, logged in ticket 07 (2026-11-28) on Almorica:

| Slot | Used for |
|---|---|
| 0 | The battle camera: the map while the player plays, AI moves, the battle menu. Its `+0x18f` is set when the Battle starts (during the pre-battle scene) and stays set through every story line; at the stronghold it is 0. |
| 1 | Story scenes and dialogue, inside a Battle and outside (save list, pre-battle scene). |
| 2 | The title screen and the stronghold screen. |
| 3 | Actions and skills: Warren's Meditate played on it for 2.9 s. |
| 4 | The game's 0.3 s move from one camera to the next (battle → dialogue → battle, battle → action → battle). `0x290ce0`, called from the frame camera, clears its `+0x18f` once it has arrived. |

A story line inside a Battle runs: slot 4 (0.3 s), slot 1, slot 4 (0.3 s), slot 0. Float vectors take 16 bytes (x, y, z, w). Y is up. Values are from the test Battle with the cursor on Denam.

| Offset | What | Default View | Left Bird's-eye |
|---|---|---|---|
| `+0x00` | eye position | (39.12, 17.65, 28.12) | (23.81, 47.87, 8.50) |
| `+0x10` | eye the camera moves toward in "chase" modes | (39.12, 17.65, 28.12) | (39.12, 17.65, 28.12) |
| `+0x20` | eye copy (start of a move) | same as `+0x00` at rest | |
| `+0x60` | up vector | (−0.354, 0.866, −0.354) | (−0.995, 0.0995, 0) |
| `+0x90` | look-at target | (19.5, 1.63, 8.5) | (19.14, 1.22, 8.5) |
| `+0xb0` | target the camera moves toward | (19.5, 1.63, 8.5) | (19.5, 1.63, 8.5) |
| `+0x18d` | mode byte (u8): 0 = at rest, others = moving (below) | 0 | 0 |
| `+0x1a0` | forward vector, copied from the view table | (−0.612, −0.5, −0.612) | (−0.0995, −0.995, 0) |
| `+0x1b0` | eye-to-target distance (float) | 32.04 | 46.88 |

Eye minus target, normalised, is exactly minus the forward vector: (0.612, 0.5, 0.612) is a Yaw of 45° and a tilt of 30° below horizontal; (0.0995, 0.995, 0) is a tilt of about 84°. **The Bird's-eye Views are not quite straight down** (84.3°), which answers the open question in [camera-survey.md](camera-survey.md): the game doesn't flatten height, it looks almost straight down.

### The view table: RVA `0xce2ea0`

Writable `.data`, 16 bytes per entry, indexed by the view. The up vectors follow at `0xce2ed0`, same indexing.

| Index | View | Forward (`0xce2ea0 + 16·i`) | Up (`0xce2ed0 + 16·i`) |
|---|---|---|---|
| 0 | Default View | (−0.612, −0.5, −0.612) | (−0.354, 0.866, −0.354) |
| 1 | right Bird's-eye View | (0, −0.995, −0.0995) | (0, 0.0995, −0.995) |
| 2 | left Bird's-eye View | (−0.0995, −0.995, 0) | (−0.995, 0.0995, 0) |

The game's picker numbers its columns left 0, middle 1, right 2; the table uses a different order.

### Downstream copies (outputs, not inputs)

- The game's view matrix, a global at RVA `0xce1af0` (row-major 4×4, D3D style). It is rebuilt every frame from the camera object by a look-at function.
- The renderer (`Mx::Graphics::blGraphics::BladeGraphicsManager`, one heap object) keeps the current projection at `+0x9831b0` and view at `+0x9831f0`. The projection is orthographic: in the Default View it is 0.0890 × 0.1583 (x × y), so the visible area is about 22.5 × 12.6 world units.
- The game hands the view matrix to the renderer through a recorded command list, not a direct call (`CommandContext::SetViewMatrix`, command type `0x15`, 64-byte payload). That's why most copies of the matrix in memory are short-lived command buffers.

## Code

| RVA | What it does | How it was identified |
|---|---|---|
| `0x2914a0` | **Camera update**, once a frame: a switch on the mode byte `+0x18d`. 0 does nothing (the camera stays where it was put). 2/3 chase the eye toward `+0x10` and the target toward `+0xb0`; 4 is the left stick's pan ([below](#the-left-sticks-pan)); 5 blends eye, target and up toward a preset whose pointer is at `+0x138`; 7/8 move around the target; 6 is another chase. Modes end by setting `+0x18d` back to 0. | Breakpoint: it's called every frame with `rcx` = the camera object. Decompiled. |
| `0x292370` | **SetLookAt**(camera, eye, target, slot): writes eye `+0x00`, target `+0x90` and derives up `+0x60` from the world up. | Hardware watchpoint on the eye: every view step writes it here. |
| `0x290e20` | **Eye from view**(out, target, view): eye = target + table[view] × (−50 − \|table[view]\|). Its twin at `0x290cf0` is byte-identical except for +50 in place of −50. | Decompiled; it's the only place the view index meets the table. |
| `0x398e60` | Battle camera controller: places the camera for the cursor through `0x290e20` and `0x292370`, copies table[view] into `+0x1a0`, and recurses to keep the cursor inside the screen. Each level places the battle camera on two cells (`0x398f78`, `0x39904d`), measures each through View build (`0x398fae`, `0x399083`) against a margin (controller `+0x15c`, `+0x160`), puts the camera back (`0x3990d0`), returns a cell that fits, or steps one cell and calls itself (`0x39936c`). With no cell that fits it never returns: ticket 37 overflowed the stack this way. | Watchpoint caller of SetLookAt during a view step; disassembly and a stack sample of the overflow (ticket 37). |
| `0x2964e0` | Look-at matrix: builds the view matrix from eye, target and up. | Watchpoint on the global view matrix `0xce1af0`. |
| `0x1a0850` | `CommandContext::SetViewMatrix`: records command `0x15` with the matrix. Called with the global matrix `0xce1af0`. | Searched `.text` for the command header `0x00400015`; breakpoint confirmed the caller. |
| `0x16bdb0` | Renderer side: plays command `0x15` and stores the matrix at `+0x9831f0`. Slot `0x1b8` of the `BladeGraphicsManager` vtable (RVA `0xbc38e8`). | Hardware watchpoint on the renderer's matrix. |

## The view controller, zoom and Snap-back

Found statically (by a subagent reading the decompiled code), then checked in the running game as noted.

### The view controller: a global at RVA `0xd6abb0`

The current Preset View isn't a single number. It is a stack of layers, and the topmost one that isn't 3 ("none") wins:

| Offset | What | Checked in game |
|---|---|---|
| `+0x00` | current view index (0 Default, 1 right Bird's-eye, 2 left Bird's-eye) | yes: 0 / 2 / 1 when stepping Default → left → right |
| `+0x04` | **the player's chosen view**, kept through Snap-backs | yes: stayed 2 through the AI turns |
| `+0x08` | input-type layer: 0 while the game, not the player, is in control | yes: 0 from the end of Denam's turn, back to 3 when his next turn started |
| `+0x0c` | target-select layer (Auto-Center Selection's view switch) | |
| `+0x10` | action layer: actions, skills and dialogue | yes: 0 for a few seconds during Warren's turn |
| `+0x14` | another layer, set every frame by `0x35b660`; purpose unknown | |

Order of precedence: `+0x14`, then `+0x10`, `+0x0c`, `+0x08`, and finally `+0x04`.

- **Stepping the view.** The per-frame camera input `0x3a7cc0` reads the right stick or J/L and calls SetPlayerView `0x397a60`. That writes `+0x04` and calls ChangeView `0x3988e0`. ChangeView installs a per-frame callback, `0x398450`, which turns forward and up from the old table entry to the new one about an axis over about 0.3 s (`ctl+0x124` = 120). The battle menu's Camera picker uses `0x397b50`, which is ChangeView without writing `+0x04`.
- **Where a view step puts the target** (ticket 43, statically and traced in the game). ChangeView, given no cell, starts from the cursor's cell: it projects the cell's point (`0x2dc4a0`) through View build of the battle camera, keeps that place on screen inside the margins (controller `+0x15c`, `+0x160`), and calls `0x399ad0` twice, which sets the camera up for the new view, builds its view and finds the point at a screen position on the plane at the cell's height: A at the middle, B at the cursor's place. The new target is cell − (B − A), so the cursor keeps its place on screen. Then, **for the Bird's-eye Views only**, a clamp keeps the screen over the map: `0x3993a0` (only ChangeView calls it, at `0x398b99`) sets the camera up for the new view on that target, builds its view, projects the same four fixed corners of the map's box (`0x2dc300`, call at `0x3994cd`) as the pan's box does, and `0x28aa80` gives how far the middle is outside the box's margins. ChangeView moves the target by that along the world axes (right Bird's-eye: x and z; left: z and x; times `0xce4990`) and copies it back (`0x398c5c`). On a turned view the corners and the axes are both wrong, as in the pan: at 180° a step from Denam put the target 23 cells off the map. `mod/src/keep_view.c` hands the clamp the stock view and the map's box turned back about the target, and turns the move it makes by the view's turn.
- **Snap-back** is the battle jobs setting layers:
  - `ChangeInputCameraModeJob` (`0x3b1300`): when the game takes control it sets `+0x08` = 0 through `0x397930`, which forces the Default View; when the player gets control back, `0x3979c0` sets `+0x08` = 3, which falls back to the player's view.
  - `ChangeInputTypeCameraModeJob` (`0x3b1360`) picks between those two from the acting unit. That it keys on AI versus player control is a guess.
  - `ChangeActionCameraModeJob` (`0x3b12a0`) sets the action layer `+0x10` through `0x3977a0`/`0x3977f0`.
  - `CameraModeRollbackJobDecorator` (`0x3b1110`) runs the job it wraps, then queues `ClearActionViewModeJob` (`0x3b1460` → `0x397830`), which clears `+0x0c` and `+0x10`.
  - Seen in game, with the left Bird's-eye View chosen: the view went to Default when Denam's turn ended, stayed Default through the guests' turns and dialogue, and came back to the left Bird's-eye View, unasked, when Denam's turn came round again.
- **The D-pad follows the view index.** The per-frame cursor code `0x35f110` branches on `ctl+0x00` (`cmp eax,2`, `test eax,eax`). That's where ticket 09 starts.

### Zoom: camera `+0x108`

Zoom is one float, a scale where bigger is closer. Checked in game: Far 0.7, Default 0.944, Near 1.4. The two end values come from the view controller (`ctl+0x12c` = 0.7 and `ctl+0x130` = 1.4). The middle one is set by an Options slider (`ctl+0x170`).

- `0x28b700` builds the orthographic projection every frame: half-extents divided by the zoom, near 1, far 1000. The projection's x scale moved from 0.0890 to 0.1320 (Near) and 0.0660 (Far).
- The zoom setters (`0x3983f0`, `0x398390`, `0x398350`) animate it over 16 frames.

### Where everything meets: View build `0x28b200`

`0x28b200`(out, camera) turns the camera object into the view matrix: eye + `+0x30`, target + `+0xc0`, the forward `+0x1a0` when the distance `+0x1b0` is set, and up rolled by `+0xf0`/`+0xfc`. Then it calls the look-at `0x2964e0`. Everything that uses the view goes through it:
- the frame's view matrix (`0x28b700`, `0x28ba70`), and so the projection × view and the inverse view used for mouse picking (`0x14028a590`, `0x14028a6f0` and others);
- the sprite billboard axes (`0xce25e0`…`0xce2600`);
- the keep-cursor-on-screen code (`0x3988e0`, `0x398e60`, `0x3993a0`, `0x3997e0`, `0x399ad0`).

What it reads from the camera (decompiled in ticket 06): eye `+0x00` plus an offset `+0x30`, target `+0x90` plus an offset `+0xc0`, the forward `+0x1a0` when the distance `+0x1b0` isn't 0 (otherwise target minus eye), up `+0x60`, a roll about the view axis by `+0xf0` + `+0xfc`, and a flag `+0x193` that shifts the matrix along the view axis by the global `0xce1ae0`. It reads nothing else from the camera, and doesn't touch the camera globals directly, so handing it a turned copy turns the whole view. Its callers: the frame camera function `0x28b700`, `0x28ba70`, `0x2ddc20` and the five keep-cursor-on-screen functions.

Only three look-at calls bypass it: the view transition's internal maths (`0x398450`), a fixed light/shadow view (`0x2db000`, which must not turn), and `0x411520` (not examined).

## Turning the view: confirmed

Two ways were tried in the test Battle with the cursor on Denam (screenshots in `analysis/harness/`, gitignored):

1. **Writing the camera object.** Eye `+0x00/+0x10/+0x20`, up `+0x60` and forward `+0x1a0` were turned 90° about the vertical axis through the target, keeping the distance. The view turned at once (`c4-before.png`, `c4-after.png`): the map's back side is modelled and textured, the sprites draw, and Denam stays centred. The game doesn't undo it while the camera rests (mode 0).
2. **Writing the view table.** Turning entry 0 (Default View) by 90°, then stepping the view away and back, makes the game animate into a turned Default View by itself (`c4-demo.mp4`, at about 11 s). Setting the entry back and stepping again returns the stock view.

What went wrong, and what it teaches:

- **Writing an eye the game didn't choose can trap the camera in a chase mode.** After experiment 1, moving the cursor put the mode byte at 3 for good: the game chases the eye toward `+0x10`, constrained to a plane, and the destination wasn't on that plane, so the chase never ended and the map drifted off screen. Copying the current eye into `+0x10` let the mode end. The mod must change the direction the game places its eye from, not the eye after the fact.
- **The eye isn't at a fixed distance.** "Eye from view" puts the eye on a plane 50 units from the world origin along the view direction, so how far it sits from the target depends on where the target is on the map. With the table turned 180°, the eye ended up about twice as far as stock. The picture then blurred (the depth-of-field focus is set for the stock distance) and the cursor-visibility code lost the map. 90° (about 42 units against 32) still looked right. A hook should turn the eye about the target and keep the stock distance, rather than turn the table.

## Unit facing

Found in ticket 06 (2026-11-27), statically and by writing memory in the running game. The mod's use of it: [ADR 0004](adr/0004-unit-facing-by-rotating-the-sprite-direction-tables.md).

- **The unit** (vtable RVA `0x687e58`, objects `0x7d0` apart) keeps its tile at `+0x14`/`+0x16` (x, z as shorts) and its direction at `+0x30`, in world terms: 0 = +x, 1 = +z, 2 = −x, 3 = −z. FaceTowards (`0x342bf0`) proves the encoding: it picks the direction from dx and dz. SetDir (`0x343400` → `0x3a2c50`) writes `+0x30` and passes the direction to the sprite.
- **The sprite** is at unit `+0x40`. `+0x00` points to a slot of the sprite bank (RVA `0xd69dd0`, 25 slots, filled by `0x2d9ca0`). Then `+0x08` frame, `+0x09` animation, `+0x0c` direction shown, `+0x18` time, `+0x1a` keyframe, `+0x1e` flip, `+0x20` x offset.
- **Sprite data ("SAS3")**: magic, 4, frame table offset, entry count (animations × 4), then the direction table at `+0x10`. Entry `anim*4 + dir` holds the keyframe sequence's offset × 2, with bit 0 meaning "mirror". SetAnimation (`0x2e2820`) stores the animation and direction and applies the first keyframes; the keyframe op at `0x2e3cb0` negates the x offset and toggles the flip when the mirror bit is set.
- **In the Default View**, idle: direction 0 = front, facing down-right; 1 = front mirrored, down-left; 2 = back, up-left; 3 = back mirrored, up-right.
- **No camera input.** No sprite code (`0x2e0000`–`0x2e7000`) reads the view index or the camera. The Bird's-eye Views show the same frames as the Default View. Writing the camera object turned 180° (with `turn.py`) left every frame unchanged too.

## Unit placement

Found in ticket 15 (2026-11-27), statically and in the running game (breakpoints, a watchpoint, memory reads). The mod's use of it: `mod/src/placement.c`.

- **Where a unit's sprite is drawn.** The unit draw (`UNIT` vtable slot 9, `0x33e6c0`) places the sprite at the unit's position `+0x20` plus a vector its caller passes (`r8`) plus two vectors on the unit (`+0xe0`, `+0x110`). The sprite draw (`0x2e18f0`) adds the sprite's own `+0x30`. In the test Battle, at rest, every unit's position is its cell's centre and all of these offsets are 0, except the vector from the caller.
- **The quad itself is camera-relative.** The quad builders (`0x2e29b0`, `0x2e3340`, `0x33f480`) lay the vertices along the billboard axes. Those are rebuilt each frame by the frame camera (`0x28b9f1`) from the view matrix View build returned, so they turn with the mod's view: right `0xce25f0`, world up × 1/cos 30° `0xce25e0`, toward the eye on the ground `0xce2600`.
- **The caller's vector comes from the view's angle.** Each frame, `0x35fcc0` works out one vector and queues every unit with it (`0x3a2610`, a depth-sorted draw list played by `0x293f40`). Sprite props such as bushes and rocks are in the same list. The vector has two halves:
  - an angle: the inverse view (`0xce2610`) applied to (0, −1, 0), laid flat, against the reference direction (1, 0, −1) loaded from `0x688db0`. Its quadrant (angle ÷ 90°) picks a cell corner from the table at `0xc9bfd0` ((0.5, 0, −0.5), (0.5, 0, 0.5), (−0.5, 0, 0.5), (−0.5, 0, −0.5)), blended toward the next corner by the remainder;
  - a correction from the active camera object (`0x28a6f0`): where a ray from its up vector, scaled by a constant, along its target − eye meets the ground plane (`0x475840`).
- **The two halves cancel in the stock views.** The result is (0, 0, 0) in the Default View and (0.145, 0, 0) in the left Bird's-eye View.
- **They stop cancelling when only the view turns.** The mod turns the view, not the camera object (ADR 0002), so the angle half turns and the correction doesn't. Measured: (0, 0, 0) at 0° and 180°, (0, 0, −1) at 90°, (−1, 0, 0) at 270°, blended in between (45°: (0, 0, −0.5)). Units and props are drawn up to a whole cell away from their shadows and cursor box. Writing the camera object instead (`turn.py`) turns both halves, and the vector is then wrong at 180° as well.
- **Turning the reference by the Yaw Offset restores the stock vector exactly.** The angle between two directions turned the same way is unchanged. Checked at every 45°, in the Default View and the Bird's-eye View: the vector matched its stock value bit for bit.

## Map objects

Found in ticket 18 (2026-12-06), statically and in the running game at the Gates of Almorica (memory reads and writes, a breakpoint). Golyat's crates, barrel and sign weren't reached; that they work the same way is likely but unchecked. The mod's use of it: `mod/src/map_objects.c`.

- **They are sprites, drawn like units.** Bushes, rocks, braziers and the like aren't in the map mesh. Each is an object with vtable `0x688ce0` (constructor `0x35dd70`, base `0x3a2560`) in the battle's draw-list manager (`[battle + 0x1b40]`: an array of up to 0xf8 object pointers, count at `+0x7c0`), the same one that holds the units. `0x3a2610` queues every active object (`+0x10`) of that manager each frame (see [Unit placement](#unit-placement)). At Almorica: 15 units and 30 map objects.
- **Same layout as a unit.** Position at `+0x20` (the cell's centre), direction at `+0x30`, sprite at `+0x40` with the fields of [Unit facing](#unit-facing). Every map object at Almorica has direction 0, x offset 0. The quad is built along the billboard axes, so a map object always faces the camera; during a turn it is a flat upright cut-out.
- **Their sprite data has the four facings too.** Each is one picture (a 128×128 `MapobjNN` texture of the map pack), but its SAS3 direction table reads, per animation: 0 = the picture, 1 = mirrored, 2 = the picture, 3 = mirrored. Almorica's bushes and rocks share bank slot 14, its braziers slot 18. That data isn't in the map pack or in `bg_common.dat`; where it's loaded from wasn't followed.
- **Single-frame objects never look their facing up again.** A sprite reads the table only in SetAnimation (`0x2e2820`) and at each new keyframe. The braziers' flame animates, so they pick up a changed table entry within a frame or two; the bushes, rocks and the unlit stand have one keyframe that never ends (`+0x0a` = `ffff`), so they keep whatever they were given at the start of the Battle. Calling the sprite's set-direction `0x2e0cd0` (SetAnimation with its own animation; base SetDir `0x3a2c50`, vtable slot 1, only calls it when the direction changes) makes one read the table again. Writing the flip byte `+0x1e` also mirrors a map object in place, since its x offset is 0.
- **A frozen copy.** A scan of memory for the vtable finds each map object twice at Almorica. Only one set is in the manager. The other changes only at End Turn, when it takes the live set's state (flip bytes included): probably the Chariot Tarot's turn snapshot. Whether a rewind copies it back as is wasn't checked (the Chariot Tarot isn't unlocked at save 001).
- **What the mod does to them** (`mod/src/map_objects.c`, ticket 18, [ADR 0004](adr/0004-unit-facing-by-rotating-the-sprite-direction-tables.md)): whenever `facing.c` has rewritten a direction table, the hook on `0x3a2610` calls set-direction on every active map object of the queued manager, so each shows its turned entry from that frame on. Checked at Almorica: all 30 mirrored at 90° and 270°, none at 0° and 180°, switching together within 2 ms of the units' quarter change.

## The cursor hand and the AT label

Found in ticket 45 (2026-12-06), in the running game at the Gates of Almorica and at Golyat (memory reads, captures measured against the frame's projection). The mod's use of it: `mod/src/facing.c`.

- **Two markers.** The blue hand (red while picking a square that can't be chosen) points down at the **cursor's** cell; the "AT" label with its small arrow marks the **acting unit**. With the cursor on the acting unit they stack.
- **The hand is a sprite in the game's data** at `0xd6ad40` (next to the view controller `0xd6abb0`, at its `+0x190`), drawn by `0x39a5f0`, `0x39a670`, `0x39a720`, `0x39a7b0`, `0x39a8a0` and `0x39a140`, called from the cursor code (`0x35f8d2`, `0x35fa20`, `0x35fbc0`, `0x35fc7e`, `0x36014c`) and from `0x3a8391`…`0x3a88f2`. It is always shown with direction 0. Its bank slot (13 at Almorica and at Golyat) holds it alone, with a one-animation table "picture, mirrored, picture, mirrored". It animates (it bobs), so it reads its table at every keyframe.
- **Both stand right at every Quarter Angle.** The hand's fingertip is within 2 px of its cell's unit across, and the AT arrow 3.3 px left of the acting unit, at 0°, 90°, 180° and 270° (projected through the frame's matrix `0xce1bf0`, which is the turned one). The hand's height above its cell changes by about ±10 px as it bobs.
- **Mirrored by the turned tables.** Permuted like every slot (ADR 0004), the hand's direction 0 read the mirrored entry at 90° and 270°. So `facing.c` leaves the hand's slot as the game loaded it, read from the sprite's `+0x00` at each update (found through the `lea rcx,[hand]` at `0x35f8d2`).
- **The AT label** isn't a mirrored sprite: it reads "AT" at every angle.
- **Another sprite at `0xd6adc0`** (view controller `+0x210`, slot 12 at Almorica, the same kind of table, animating on the free cursor) flips at 90° and 270° too. Not identified; hiding it for a capture showed nothing missing.

## Cursor directions

Found in ticket 09 (2026-11-28), statically, and checked in the game.

- **The direction word** (RVA `0xce1a2c`): bits 2, 3, 4 and 5 are up, down, left and right, from the D-pad and from W/S/A/D alike. Only two functions read it.
- **The cursor move** `0x35f110` (once a frame, on the free cursor and while picking a square): it turns the bits into a one-square step in x or z, keeps it on the map, moves the cursor (`+0x1cc0`/`+0x1cc2`) and places the camera for it.
- **The facing choice** `0x36bf50` (choosing a facing at the end of a turn): it turns the bits into a unit direction (0 = +x, 1 = +z, 2 = −x, 3 = −z, as in [Unit facing](#unit-facing)). With the mouse (`0xce2dc0` = 2) it picks with the pointer instead, through `0x36b050`.
- **Both map them the same way**, by the view index and the Cursor Movement Style (the byte at `+0x2d` of the settings object, whose pointer is at RVA `0xce4e30`):

  | View | Up | Right | Down | Left |
  |---|---|---|---|---|
  | Default View with Style A (the default), right Bird's-eye View | −z | +x | +z | −x |
  | Default View with Style B, left Bird's-eye View | −x | −z | +x | +z |

  Each row is the previous direction turned a quarter: the mapping is a rotation, and Style B is Style A turned a quarter back. In the Default View with Style A, up is −z, which is up-right on screen, so the game's choice sits 45° clockwise of the pressed direction (−45° with Style B, 0° in a Bird's-eye View).
- **The mod** turns the pressed direction by whole quarter turns while either function runs (`mod/src/cursor.c`). Nothing else reads the word, so menus and the command ring keep the plain directions.

## Pad input and Awaiting Input

Found in ticket 08 (2026-11-28), statically, and checked in the game. The mod's use of it: `mod/src/camera_mode.c`.

- **One way in for the pad.** The exe imports `XInputGetState` from `XINPUT9_1_0.dll` (import slot RVA `0x65b9a0`) and calls it in two places: the pad poll `0x10a420`, which reads pads 0–3 into the pad table, and `0x0b76d1`. Steam Input and DirectInput aren't used for the pad. So whatever the slot returns is all the game knows of the pad.
- **The pad table** (RVA `0xfc5900`, `0x14` bytes a pad): `+0x00` status (0 connected, 2 not), then the `XINPUT_GAMEPAD`: `+0x04` buttons, `+0x06` left trigger, `+0x07` right trigger, `+0x08` left stick X/Y, `+0x0c` right stick X/Y. It keeps its value between frames, so it can be sampled from outside to see what the game was given. The input words at `0xce1a20`… are built from it each frame and are cleared before a sampler can read them.
- **The camera input `0x3a7cc0`** (the right stick's view step and zoom, J/L and I/K) runs once a frame, only in the states where the player can move the camera. Its callers seen in game: `0x368d90` (command ring), `0x36887a` (unit browsing with LB/RB), `0x3698b8` (picking a destination), `0x3b6fa9` (the facing choice). It never ran during AI turns, actions, story lines or the tutorial dialogue. So "it ran in the last 0.1 s" is the mod's test for Awaiting Input. Callers not yet seen: `0x368875`, `0x369c10`, `0x36a1cd`, `0x45d87c`.
- **The game's zoom step** is read from the right stick's Y alone, so passing only that axis to the game steps its zoom.
- **The input word** (RVA `0xce1a20`) is what the camera input reads: bit `0x2000000` zooms in and `0x4000000` out (the I and K keys, the right stick's up/down). It steps once per press and waits until both bits are clear, so setting one bit for one call is one zoom step (ticket 10, the mouse wheel).
- **Keyboard and mouse** come from window messages, which the main loop takes with `PeekMessageW(PM_REMOVE)`, `TranslateMessage`, `DispatchMessageW` (`0x1602f3`…`0x16036f`); its other `PeekMessageW` calls only look for `WM_QUIT`. The pointer is read with `GetCursorPos` (four callers). DirectInput (`0x0b73a7`) serves only generic game controllers, and the one `GetAsyncKeyState` call reads Shift for text input.

## The left stick's pan

Found in ticket 22 (2026-11-29), statically and in the running game (watchpoints on the eye, the camera's own log of each pan frame). The mod's use of it: `mod/src/keep_view.c`.

- **A pan is a one-frame camera move.** The camera input `0x3a7cc0` reads the stick each frame and calls `0x28b600`, which calls `0x292510` and sets mode 4. `0x292510` stores the shift in screen pixels divided by the zoom at `+0x114` (x) and `+0x118` (y, down). It copies the eye to `+0x20`, the target to `+0xb0` and up to `+0x80`, and sets the step count `+0x186` to 1. The input also sets `+0x18c` = 2 and stores the map's box (`0x2dc300`) at `+0x140`/`+0x150`.
- **The clamp.** The frame's camera code `0x2925f0` runs before the camera update. With `+0x18c` = 2 it gets the map's box on screen from `0x28a740`, and `0x28aa80` turns it into how far the middle of the screen may move (margins of 112 and 104 pixels). It then cuts `+0x114`/`+0x118` so that the middle of the screen stays over the box. Exactly (ticket 47, from the disassembly): `0x28aa80` gives 240 − L − mx and 135 − T − my, where mx = 112 and my = 104 unless the box is narrower than 256 or shorter than 192 pixels, and the clamp adds 112 and 104 back, so its test is L ≤ 240 + shift x ≤ R and T ≤ 135 + shift y ≤ B: the middle of the screen stays inside the bounding rectangle of the map's box on screen, not over the map. At 0° a long pan in any direction ends on backdrop; up, it ends level with the top of the tallest corner (Almorica: the castle's top at the far corner, the middle's line of sight 5.8 units from the terrain). It calls `0x28a740` with its last argument 1, which projects through the matrix at `0xce1b30` (0 would use the frame's `0xce1bf0`).
- **The box on screen** (`0x28a740`, its only caller is the clamp) projects four fixed corners through the frame's view: left from (min x, min y, max z), top from (min x, max y, min z), right from (max x, min y, min z), bottom from (max x, min y, max z). In each of the three stock views these are the outermost corners.
- **Mode 4** (camera update `0x291831`) moves the eye by (R × x − U × y) × k from `+0x20`, where U = `+0x80`, R = normalize(D × U), D = `+0xb0` − `+0x20`, and k is the global `0xce4990`. It then drops the eye onto the plane 50 units from the origin along the forward, as every chase does, and puts the target at eye + forward × distance.
- **Why it ran away at a turned view.** The clamp measures through the turned view (ADR 0002), but mode 4 moves along the game camera's stock R and U. At 180° the pan moves the map the opposite way on screen. The box also comes out inside out, because its fixed corners are no longer the outermost. So each frame's correction pushed further out: 7·10⁶, 10¹², 10¹⁴.
- **The box's top at a turned view** (ticket 47). The box's top is the map's tallest point, at every corner of the box. The stock view's far corner is where a map is built tall, so the rectangle's top is the map's own; a turned view's far corner is the map's low front (Almorica at 180° and 270°: heights 3 and 4 against the castle's 30), so a long pan up went on into 9 to 11 units of empty air, and the middle's line of sight ended about 10 units from any terrain. On a turned view `keep_view.c` cuts the box on screen down to the box around the map mesh's own shape: the highest and lowest vertex of each column of the mesh (x and z bucketed by a quarter cell), each projected by `0x28a740`. Any linear measure of a column is largest at its top or foot, so those points stand for the whole mesh. At 0° nothing changes.
- **The map's outline at a turned view** (ticket 68). Ticket 47's box still let a turned pan end with only backdrop: at 135° and 315° Almorica's castle stands at the screen's side, so its top sets the rectangle's top there while the middle's line of sight runs on 9 units past the far edge. On a turned or tilted view `keep_view.c` now cuts the clamped shift further, so the middle's line of sight still meets the map (the game's mesh and the turned view's new faces): the map is projected onto the plane square to the turned line of sight, the middle is the pivot's point there, and a shift moves it linearly (mode 4 moves the eye by the push × t × k, k the global `0xce4990`, loaded at `0x2918ff`, camera update + `0x45f`). A shift that would take the middle off the map takes it to the nearest point of the map's outline instead, so a pan pushed across an edge slides along it; a middle already off the map may not go further off. At 0° untilted nothing changes.
- **Another move with the same flaw:** `0x3a3640` (called from `0x3a7280`) keeps a point inside a 200 × 100 box in the middle of the screen. It measures through the turned view and pushes along the stock right (`0x290e90`) and up, then calls "eye from point" `0x290dc0` and chase mode 2 (`0x28b590`). It wasn't seen running in ticket 22's tests.
- **The cursor following has it too** (ticket 41). On each step of the cursor, the cursor move `0x35f110` measures how far the new cell is outside the screen's margins (`0x397680`: the cell's point from `0x2dc4a0`, projected with the frame's matrix `0xce1bf0` by `0x28a910`, so on the turned screen; two pixel counts on a 480 × 270 screen, 0 inside the margins). It pushes the eye by those along the stock right (`0x290e90`) and up (`+0x60`), times `0xce4990` / zoom, hands eye + push to eye from view (call at `0x35f3a4`) and starts a chase (`0x28b5c0`). At 180° each push moved the picture the wrong way, so the cursor ended twice as far out and the camera left the map after a few presses. `mod/src/keep_view.c` redirects that call and solves the push for the turned screen, about the target, since the game's move puts the pivot back on the target.
- **The target is always on a plane.** Every chase and pan keeps the eye on its plane, so the target stays on the plane square to the stock forward at the eye's distance. The turned view turns about that target. A screen-up pan on a turned view therefore has to lift the target off the ground: by twice the shift at 180°, and more toward 110° and 250°, where the turned view sees that plane edge-on. So since ticket 37, after a left-stick pan, the mod turns the battle camera's view about the point where the stock line of sight through the target meets the ground (`mod/src/ground.c`): the target may float, the pivot doesn't. Once the game moves the camera itself, the pivot goes back to the target (eased), because the game's cursor following expects the view to move with the target. A target within one height step of the map is its own pivot (the game looks a step above the cell it centres on), and so is any camera the game only tries out within a frame, such as `0x398e60`'s.

## Render flags

The game records a draw's state as commands in a list the renderer plays later (format and recorders in ticket 66). The mod records the same commands around its own draws: the faded Pieces and the Figures (`mod/src/fade.c`). Settled in the game in ticket 73 (2026-12-08); ticket 66 had read 0x01 and 0x02 the other way round.

- **The flag word** is at renderer `+0x98012c`. Command `0x2d` (recorder `0x1a1450`; payload: bits, on) sets or clears bits; `0x2b` (payload: mask) pushes it and `0x2c` pops it, putting the masked bits back. The map's draw (`0x37cf30`) sets 0x10, 0x08, 0x02, 0x01 and 0x40.
- **0x02: the depth test.** Clearing it for the faded Pieces drew them over everything: on the hillside town (`bg000_50_c0_t00`) at 200°, the houses behind and below the front plateau showed through its grass and cliff (what ticket 67 shipped). With it set, the plateau's grass and cliff are pixel for pixel the same as with the fade off. A unit's own draw sets it (`2d(2,1)`), which is why flags set before a unit can't take its test away.
- **0x01: depth writes.** With it set, the faded castle wall at Almorica 180° cut the units, move-range panels and braziers behind it; with it cleared they draw whole over the wall, with the plateau still solid in front. Clearing 0x02 alone also lets them show, since no depth test means no depth writes either; that is what ticket 66 saw for both bits.
- **0x80: blending** (with command `0x18`'s mode 4: source alpha over; ticket 66). **0x08, 0x10** change the lighting. **0x40** builds a stencil block (`0x16a5e2`).
- **Command `0x1f`: the depth compare** (renderer `+0x98018c`): 2 less, 8 always. A unit records its own.
- **Statically** (draw handler `0x16a110`), bit 1 goes to the draw description's `+0x37` and bit 0 to `+0x39`; `0x6c519` copies them to `+0xd8` and `+0xd9` of the material state, and `0xd0138` on to `+0x15c` (as a 32-bit value) and `+0x19c` (a byte). The path wasn't followed to the Direct3D 11 call; the game is what settled it.

## The frame's command list

Found offline for ticket 83's Version Notice (`mod/src/notice.c`), 2026-12-08.

- **One list a frame.** The render function records the whole frame (`0x2c1860`, called at `0x1ded75`) and then plays it (`0x1a19c0`, called at `0x1dedff`), both on the game's main thread. The frame object is the global `0xce37f0`; its `+0x60` is the frame's command context (head `+0x00`, tail `+0x10`, allocator `+0x18`, as ticket 66 found for the map's context), returned by `0x298100`. `0x297d80` begins the frame (it flips a double buffer at `+0xb0`), the screen's own draw function comes from the table `0xc9ab50` indexed by the global `0xce4ee0`, the layers follow (`0x1985d0`), and `0x298090` closes the list: it records command `0x01` (the end) and keeps the head at `+0x88` for the player. Command `0x29` plays a sub-list.
- **Recorders.** The game's command recorders sit at `0x1a0400`–`0x1a18a0`, one short function per command: `0x2a` the vertex format (`0x1a13c0`), `0x09` the vertex pointer (`0x1a05d0`), `0x24` a draw (`0x1a0ce0`: primitive, count), `0x16` the projection (`0x1a08a0`), `0x23` the scissor (`0x1a0c90`), plus those in [Render flags](#render-flags).
- **Vertex formats are the PSP's** (`0x980588` in the renderer): bit 0 texture coordinates as two u16, bit 1 as two floats, bit 2 a colour (u32), bit 3 a normal (three floats), bit 4 a position as three s16, bit 5 as three floats, bit 6 "through" (positions already on the screen, no matrix). Primitives too: 1 lines, 2 a line strip, 3 triangles, 4 a strip, 6 sprites (two vertices, opposite corners, expanded to a quad by `0x19d860`).
- **The screen is 480 x 270.** Through positions and the scissor (`0x16d550`) are in a 480 x 270 screen, y down, stretched over the render target bound last (the renderer `0xf6c780`, `+0x980210`; its width at `+0x10`, height `+0x14`). The game's UI works in 1920 x 1080 and divides by 4 (`0x19268e`). Its untextured fill (`0x273270`) records format `0x64` (colour, float position, through), primitive 6, two vertices of 16 bytes (colour, x, y, z), after clearing render flag `0x08`.
- **The title screen** is `Title::MasterControl` (vtable `0x691d88`, 0x328 bytes), a singleton at `0xf30e48`: created by `0x4247d0` when it's null, cleared by its destructor (`0x4240ec`). Its siblings are the title's TopMenu, TitleBG, ChrMake, BirthDayInputMenu and MenuTarot (New Game's name, birthday and tarot questions).

## Byte patterns

Made with `tools/memscan/mkpattern.py` (it wildcards rel32 calls and RIP-relative displacements), checked for one match in the analysis copy's `.text`, and checked in the running game with `memscan scanexe`. Each matched once, at the same RVA as in the analysis copy.

- View build `0x28b200` (the yaw hook, ADR 0002):
  ```
  48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 55 41 56 41 57 48 8D 68 A1 48 81 EC D0 00 00 00 48 8B F9 0F 29 70 D8 48 8D 4D C7
  ```
- Frame camera `0x28b700` (its `lea rbx` at +0x1d gives the camera array, whose first entry is the battle camera):
  ```
  48 8B C4 48 89 70 18 55 48 8D 68 A1 48 81 EC E0 00 00 00 48 89 58 08 33 F6 48 89 78 10 48 8D 1D ?? ?? ?? ?? 8B FE C7 05 ?? ?? ?? ?? FF FF FF FF
  ```
- Set a unit's sprite bank `0x3423b0` (its `lea rcx` at +0x10 gives the sprite bank, RVA `0xd69dd0`):
  ```
  48 89 5C 24 08 57 48 83 EC 20 48 8B F9 48 63 C2 48 8D 0D ?? ?? ?? ?? 45 33 C0 33 D2 48 8D 04 C1 66 C7 87 A4 00 00 00 00 00
  ```
- Unit sprite offset `0x35fcc0` (`movaps xmm0, [reference]` at +0x1f, its displacement at +0x22):
  ```
  48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 55 41 56 41 57 48 8D 68 A1 48 81 EC F0 00 00 00 0F 28 05 ?? ?? ?? ?? 4C 8B F2 0F 29 70 D8 48 8B F1
  ```
- Draw-list queue `0x3a2610` (its first 5 bytes move to the mod's gateway; ticket 18):
  ```
  48 89 5C 24 10 48 89 6C 24 18 56 41 54 41 55 41 56 41 57 48 83 EC 70 48 8B F1
  ```
- Map object constructor `0x35dd70` (its `lea rax` at +0x0e gives the map object vtable, RVA `0x688ce0`):
  ```
  40 53 48 83 EC 20 48 8B D9 E8 ?? ?? ?? ?? 48 8D 05 ?? ?? ?? ?? 48 89 03 33 C0 48 89 83 20 01 00 00 48 89 83 28 01 00 00 88 83 38 01 00 00 48 8B C3 C7 83 30 01 00 00 CD CC 4C 3E
  ```
- Sprite set-direction `0x2e0cd0` (SetAnimation with the sprite's own animation; the bytes after its `int3` begin the next function, which makes it unique):
  ```
  44 8B C2 41 B1 01 0F B6 51 09 E9 ?? ?? ?? ?? CC 4C 8B DC 57 41 55 48 81 EC 28 01 00 00
  ```
- Sprite bank loader `0x2d9ca0` (`cmp rax, 0x19` at +0x13: the bank has 25 slots):
  ```
  45 33 C0 4C 8B D1 44 39 42 04 7E 27 41 8B C0 4C 8D 4A 08 48 83 F8 19 7D 1A 41 8B 09 41 FF C0 48 03 CA 49 83 C1 04 49 89 0C C2
  ```
- Cursor move `0x35f110` (its first 7 bytes move to the mod's gateway):
  ```
  48 8B C4 44 88 48 20 88 50 10 55 53 57 48 8D 68 B1 48 81 EC 00 01 00 00 0F 29 70 B8 48 8B D9 F3 0F 10 35 ?? ?? ?? ?? 48 89 70 18
  ```
- Facing choice `0x36bf50` (first 6 bytes to the gateway; `lea rcx,[view controller]` at +0x35, `mov rax,[settings]` at +0x56, `mov ecx,[directions]` at +0x63):
  ```
  40 53 48 83 EC 20 66 83 3D ?? ?? ?? ?? 02 48 8B 41 48 0F B6 50 30 0F B6 DA 75 1A E8 ?? ?? ?? ?? 66 83 F8 FF 0F 8E ?? ?? ?? ?? 0F BF D8 8B C3 48 83 C4 20 5B C3 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 F8 02 74 5D 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 85 C0 75 0D 48 8B 05 ?? ?? ?? ?? 80 78 2D 00 75 40 8B 0D ?? ?? ?? ?? 8B C1
  ```
- Camera input `0x3a7cc0` (its first 10 bytes move to the mod's gateway):
  ```
  48 89 5C 24 10 48 89 74 24 20 4C 89 44 24 18 57 41 54 41 55 41 56 41 57 48 83 EC 60 44 8B 35 ?? ?? ?? ?? 49 8B F8 45 8B FE
  ```
- Camera update `0x2914a0`:
  ```
  4C 8B DC 55 57 49 8D 6B A1 48 81 EC B8 00 00 00 0F BE 81 8D 01 00 00 48 8B F9 FF C8 41 0F 29 73 D8 0F 28 F1 83 F8 07 0F 87 ?? ?? ?? ??
  ```
- The map's box on screen `0x28a740` (only the clamp calls it; its first 5 bytes move to the mod's gateway):
  ```
  48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 4C 89 74 24 20 55 48 8B EC 48 83 EC 60 F3 0F 10 02 48 8D 05 ?? ?? ?? ?? F3 0F 10 4A 04
  ```
- Cursor move's placing of the camera `0x35f379` (`lea r8,[battle camera]` at +0, the call to eye from view at +0x2b):
  ```
  4C 8D 05 ?? ?? ?? ?? 48 8D 55 97 48 8D 4D 97 E8 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 44 8B C0 48 8D 55 97 48 8D 4D F7 E8 ?? ?? ?? ?? 0F 28 05 ?? ?? ?? ?? 4C 8D 45 E7 48 8D 55 F7 0F 29 45 E7 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 0F B7 0F
  ```
- ChangeView's clamp `0x398b48` (the call to the clamp `0x3993a0` at +0x51, the copy of the moved target back at +0x10c, checked by its bytes; ticket 43):
  ```
  4C 8D 45 A0 48 8D 55 80 48 8D 4D 50 E8 ?? ?? ?? ?? 4C 8D 44 24 70 48 8D 55 50 48 8D 4C 24 40 E8 ?? ?? ?? ?? 49 8D 9E 90 00 00 00 48 8B CB 48 8D 54 24 40 E8 ?? ?? ?? ?? 48 8D 44 24 40 48 8B D3 4C 8D 4C 24 30 48 89 44 24 20 4C 8D 45 50 41 8B CF E8 ?? ?? ?? ?? 48 8B D3 48 8D 4C 24 50 E8 ?? ?? ?? ?? F3 0F 10 4C 24 30 44 0F 2F C1 F3 0F 10 15 ?? ?? ?? ?? 77 13 F3 0F 10 45 54
  ```
- The clamp's call for the map's box `0x3994b2` (call `0x2dc300` at +0x1b):
  ```
  48 8D 15 ?? ?? ?? ?? 48 8D 4C 24 50 E8 ?? ?? ?? ?? 48 8D 54 24 50 48 8D 4C 24 40 E8 ?? ?? ?? ?? F3 0F 10 44 24 40 4C 8D 44 24 20
  ```
- Keep a point on screen `0x3a3640`, its tail (the call to eye from point at +0x22):
  ```
  4D 8B C6 48 8D 54 24 40 48 8D 4C 24 40 E8 ?? ?? ?? ?? 4D 8D 86 A0 01 00 00 48 8D 54 24 40 48 8D 4D 80 E8 ?? ?? ?? ?? F3 0F 10 1D ?? ?? ?? ?? 48 8B D0 41 0F 28 D7 49 8B CE E8 ?? ?? ?? ?? 0F 28 BC 24 10 01 00 00
  ```
- SetLookAt `0x292370`:
  ```
  48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 60 49 8B E8 49 63 F9 4C 8B C2 48 8B F2 48 8B D9 48 8B D5 48 8D 4C 24 50
  ```
- ChangeView `0x3988e0`:
  ```
  4C 8B DC 45 89 43 18 55 53 57 41 56 41 57 49 8D AB 28 FF FF FF 48 81 EC B0 01 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 60
  ```
- SetPlayerView `0x397a60` (its `lea rcx` at +0x16 gives the view controller's container, RVA `0xd6ab80`; the controller is at +0x30):
  ```
  48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 48 8B F9 41 0F B6 D8 48 8D 0D ?? ?? ?? ?? 8B F2 E8 ?? ?? ?? ?? 84 DB 74 42
  ```
- Input layer → Default View `0x397930` (snap-back):
  ```
  40 53 48 83 EC 30 48 8B D9 C6 81 28 01 00 00 00 33 C9 8B 53 14 89 4B 08 83 FA 03 75 12 8B 53 10 83 FA 03 75 0A 83 7B 0C 03
  ```
- Input layer → player's view `0x3979c0` (restore):
  ```
  40 53 48 83 EC 30 8B 51 14 48 8B D9 C6 81 28 01 00 00 00 C7 41 08 03 00 00 00 83 FA 03 75 13 8B 51 10 83 FA 03 75 0B 8B 51 0C
  ```
- Action layer set `0x3977a0`:
  ```
  8B C2 89 51 10 8B 51 14 C7 44 24 10 FF FF FF FF 83 FA 03 75 26 3B C2 74 0F 44 8B 44 24 10 8B D0 45 33 C9 E9 ?? ?? ?? ??
  ```
- Action/target layers cleared `0x397830`:
  ```
  8B 51 14 C7 41 0C 03 00 00 00 C7 41 10 03 00 00 00 C7 44 24 08 FF FF FF FF 83 FA 03 75 0B 8B 51 08 83 FA 03 75 03 8B 51 04
  ```
- Look-at matrix `0x2964e0`:
  ```
  48 8B C4 48 89 58 10 55 48 8D 68 A1 48 81 EC C0 00 00 00 0F 29 70 E8 0F 29 78 D8 44 0F 29 40 C8 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 17 F3 41 0F 10 41 08 0F 57 C9 F3 41 0F 10 51 04
  ```
- Eye from view `0x290e20` has no unique pattern: its twin `0x290cf0` is the same code with another constant. Both `lea` the view table, so either match locates the table.

## How it was found

All of it from Linux, against the running game under Proton. `kernel.yama.ptrace_scope` is 0 on this machine, so the game's memory and threads can be read and debugged as the user.

- `tools/memscan/memscan` (C; build with `tools/memscan/build.sh`) reads and writes the game's memory through `/proc/PID/mem`. It saves the game's 3.4 GB of writable memory in about a second and diffs snapshots. It also scans the exe image for patterns.
- `tools/memscan/turn.py` (Python, on the host) turns the camera object to a Yaw Offset about its target, or spins it smoothly for clips. Added in ticket 05; see [hidden-sides.md](hidden-sides.md).
- `tools/memscan/watch.sh` (gdb hardware watchpoint: who writes this address), `brk.sh` (registers and stack at a code address) and `trace.sh` (gdb `dprintf` at many addresses). gdb attaches only for a few seconds and then detaches. Keep the hit count low: the game stalls while gdb prints, and a long stall disturbs the camera's animation.
- The route: snapshot diffs across the three Preset Views → the renderer's view matrix → watchpoint → command list player → command recorder (`0x00400015`) → the global view matrix → watchpoint → look-at → camera update → camera object → watchpoint during a view step → SetLookAt, eye from view, the view table.
- Snapshot diffing alone failed. Command buffers, vertex buffers and per-frame UI state change with the view as well, so tens of thousands of addresses "followed" the view. Yaw isn't stored as an angle anywhere, in floats, doubles or 8/16/32-bit integers.
