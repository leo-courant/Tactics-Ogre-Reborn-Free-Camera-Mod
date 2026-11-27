# The battle camera in the game's code

Where the game keeps its battle camera and which code moves it, found in ticket 04 (2026-11-27) on the stock Steam exe. Addresses are RVAs: add the exe's load address (Wine uses its preferred base, `0x140000000`). They hold for this build only. The mod finds code by the byte patterns at the end, never by these numbers ([ADR 0001](adr/0001-stock-exe-runtime-mod.md)). The analysis tools are described in [How it was found](#how-it-was-found).

## In one paragraph

The game's camera is an orthographic look-at camera. Each Preset View is one entry in a small table of view directions. When the game places the camera, it takes the point to look at (normally the cursor), picks the table entry for the current view, and puts the eye on the far side of that point along that direction. Yaw is never stored as an angle: it is implied by the eye's position around the target. So the game's camera can turn to any Yaw by changing the direction it is given, and the game then turns its own camera, animation and cursor-follow included (shown below).

## Data

### The camera object: a global at RVA `0xce1c30`

One instance, in the exe's `.data`. Float vectors take 16 bytes (x, y, z, w). Y is up. Values are from the test Battle with the cursor on Denam.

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
| `0x2914a0` | **Camera update**, once a frame: a switch on the mode byte `+0x18d`. 0 does nothing (the camera stays where it was put). 2/3 chase the eye toward `+0x10` and the target toward `+0xb0`; 5 blends eye, target and up toward a preset whose pointer is at `+0x138`; 4/7/8 move around the target; 6 is another chase. Modes end by setting `+0x18d` back to 0. | Breakpoint: it's called every frame with `rcx` = the camera object. Decompiled. |
| `0x292370` | **SetLookAt**(camera, eye, target, slot): writes eye `+0x00`, target `+0x90` and derives up `+0x60` from the world up. | Hardware watchpoint on the eye: every view step writes it here. |
| `0x290e20` | **Eye from view**(out, target, view): eye = target + table[view] × (−50 − \|table[view]\|). Its twin at `0x290cf0` is byte-identical except for +50 in place of −50. | Decompiled; it's the only place the view index meets the table. |
| `0x398e60` | Battle camera controller: places the camera for the cursor through `0x290e20` and `0x292370`, copies table[view] into `+0x1a0`, and recurses to keep the cursor inside the screen. | Watchpoint caller of SetLookAt during a view step. |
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

Only three look-at calls bypass it: the view transition's internal maths (`0x398450`), a fixed light/shadow view (`0x2db000`, which must not turn), and `0x411520` (not examined).

## Turning the view: confirmed

Two ways were tried in the test Battle with the cursor on Denam (screenshots in `analysis/harness/`, gitignored):

1. **Writing the camera object.** Eye `+0x00/+0x10/+0x20`, up `+0x60` and forward `+0x1a0` were turned 90° about the vertical axis through the target, keeping the distance. The view turned at once (`c4-before.png`, `c4-after.png`): the map's back side is modelled and textured, the sprites draw, and Denam stays centred. The game doesn't undo it while the camera rests (mode 0).
2. **Writing the view table.** Turning entry 0 (Default View) by 90°, then stepping the view away and back, makes the game animate into a turned Default View by itself (`c4-demo.mp4`, at about 11 s). Setting the entry back and stepping again returns the stock view.

What went wrong, and what it teaches:

- **Writing an eye the game didn't choose can trap the camera in a chase mode.** After experiment 1, moving the cursor put the mode byte at 3 for good: the game chases the eye toward `+0x10`, constrained to a plane, and the destination wasn't on that plane, so the chase never ended and the map drifted off screen. Copying the current eye into `+0x10` let the mode end. The mod must change the direction the game places its eye from, not the eye after the fact.
- **The eye isn't at a fixed distance.** "Eye from view" puts the eye on a plane 50 units from the world origin along the view direction, so how far it sits from the target depends on where the target is on the map. With the table turned 180°, the eye ended up about twice as far as stock. The picture then blurred (the depth-of-field focus is set for the stock distance) and the cursor-visibility code lost the map. 90° (about 42 units against 32) still looked right. A hook should turn the eye about the target and keep the stock distance, rather than turn the table.

## Byte patterns

Made with `tools/memscan/mkpattern.py` (it wildcards rel32 calls and RIP-relative displacements), checked for one match in the analysis copy's `.text`, and checked in the running game with `memscan scanexe`. Each matched once, at the same RVA as in the analysis copy.

- View build `0x28b200` (the yaw hook, ADR 0002):
  ```
  48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 55 41 56 41 57 48 8D 68 A1 48 81 EC D0 00 00 00 48 8B F9 0F 29 70 D8 48 8D 4D C7
  ```
- Camera update `0x2914a0`:
  ```
  4C 8B DC 55 57 49 8D 6B A1 48 81 EC B8 00 00 00 0F BE 81 8D 01 00 00 48 8B F9 FF C8 41 0F 29 73 D8 0F 28 F1 83 F8 07 0F 87 ?? ?? ?? ??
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
