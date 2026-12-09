# The mod DLL

The mod is `dinput8.dll`, a proxy for the DirectInput DLL the game imports. Source is in `mod/src/`. Why it works this way: [ADR 0001](adr/0001-stock-exe-runtime-mod.md).

## Build

One-time setup: Zig 0.17.1, unpacked into `~/.local/opt` (Zig is one static binary; nothing goes system-wide).

```sh
curl -fLO https://ziglang.org/download/0.17.1/zig-x86_64-linux-0.17.1.tar.xz
echo "3581863e3cbcfd0fce0efc682ce7e9e93da96668a977791d356a26d2a7e9b17a  zig-x86_64-linux-0.17.1.tar.xz" | sha256sum -c
tar -xJf zig-x86_64-linux-0.17.1.tar.xz -C ~/.local/opt && rm zig-x86_64-linux-0.17.1.tar.xz
```

Then, from the repo root, whenever the source changes:

```sh
mod/build.sh        # -> build/dinput8.dll
```

`ZIG=/path/to/zig mod/build.sh` uses another Zig.

## Cut a version (ticket 88)

`mod/VERSION` is the only place the number is written. It feeds the zip's name, the first log line, `README.txt`'s title, the Version Notice, the git tag `vX.Y.Z` and Nexus's version field.

1. Pick the number by the rule at the top of `CHANGELOG.md`: fixes only, the last part; new features or settings, the middle one; anything that makes an older ini or older edits stop working, the first.
2. Write it in `mod/VERSION`, and add its entry at the top of `CHANGELOG.md`: `## X.Y.Z`, then what changed, in player words.
3. `make package` builds `build/tor-free-camera-X.Y.Z.zip`, with the changelog as `CHANGELOG.txt` (Windows line endings). It stops at once if the changelog's newest `## ` line doesn't name `mod/VERSION`. It needs Zig, the game installed (the edits' check and export read its `Data/bg`; `MESHES_ARGS="--bg DIR"` points elsewhere), and the editor's Python (`analysis/editor/venv`, made on first use with Pillow from pip; in a git worktree, a symlink to the main tree's works).
4. Commit, then `git tag vX.Y.Z`, and upload the zip with version X.Y.Z.

## Install and remove (Proton)

- **Install:** copy `build/dinput8.dll` into the game folder, next to `Tactics Ogre Reborn.exe`.
- **Remove:** delete `dinput8.dll` (and `tor-free-camera.log`, `tor-free-camera.ini`, the `tor-free-camera-edits` folder) from the game folder. The game is then stock: Proton's log shows Wine's built-in `dinput8.dll` loading, and no mod log is written.
- **The launch option `WINEDLLOVERRIDES="dinput8=n,b" %command%` isn't needed under Proton Experimental.** Wine loads a DLL found next to the exe before its own built-in one. Tested 2026-11-27: the mod loaded with no override set, and the prefix has no dinput8 override either. So removing the override does not uninstall the mod; deleting the file does. The option is harmless, and may matter on other Wine or Proton versions; ticket 11 decides what the install instructions say.
- **With the test harness:** copy the file in, then run `tor.sh start` as usual. `TOR_ENV="WINEDLLOVERRIDES=dinput8=n,b"` works too and changes nothing.

## Log

Each start overwrites `tor-free-camera.log` in the game folder. A healthy start looks like this:

```
tor-free-camera 0.0.7 (ticket 10: settings file, keyboard and mouse Camera Mode) loaded as dinput8.dll into ...\Tactics Ogre Reborn.exe
exe base ..., .text RVA 0x1000 size 0x6591ee
in DllMain: pad poll pattern: 0 matches                       <- code still encrypted
waiting for decryption: redirected the exe's _initterm_e import (slot RVA 0x65bbc0)
game code running: first _initterm_e call from .text, return RVA 0x550b7b (analysis copy: 0x550b7b), ...
after decryption: pad poll found at 000000014010A420 (RVA 0x10a420, analysis copy: 0x10a420), 1 match; pad table at RVA 0xfc5910 ...
settings: read tor-free-camera.ini (0 problems): invert stick turn 0, stick zoom 0, wheel zoom 0; ...
hidden sides: group draw at RVA 0x37d6aa (analysis copy: 0x37d6aa) hooked; ... switch at ...
facing: sprite bank at RVA 0xd69dd0 (analysis copy: 0xd69dd0), 25 slots
facing: cursor hand sprite at RVA 0xd6ad40 (analysis copy: 0xd6ad40)
placement: unit sprite offset at RVA 0x35fcc0 (analysis copy: 0x35fcc0); reference (1, 0, -1) at RVA 0x688db0 (0x688db0) now read from ...
yaw: View build at RVA 0x28b200 (analysis copy: 0x28b200) hooked; battle camera at RVA 0xce1c30 (0xce1c30); offset at ...
keep view: ...
cursor: cursor move at RVA 0x35f110 (analysis copy: 0x35f110) and facing choice at RVA 0x36bf50 (0x36bf50) hooked; directions at RVA 0xce1a2c (0xce1a2c), view controller RVA 0xd6abb0 (0xd6abb0)
kbm: PeekMessageW import at RVA 0x65b790 and GetCursorPos import at RVA 0x65b6a0 redirected
camera mode: camera input at RVA 0x3a7cc0 (analysis copy: 0x3a7cc0) hooked, input word at RVA 0xce1a20 (0xce1a20); XInputGetState import at RVA 0x65b9a0 (0x65b9a0) redirected
fade: battle global at RVA 0xd6ab80 ...
map objects: draw-list queue at RVA 0x3a2610 (analysis copy: 0x3a2610) hooked; vtable RVA 0x688ce0 (0x688ce0), set-direction RVA 0x2e0cd0 (0x2e0cd0)
ground: battle global at RVA 0xd6ab80 ...
glow: effect quad call at RVA 0x50c94f ...
parts: all 13 started
proxy: real dinput8.dll loaded ...
```

Each map the game draws adds a line once, e.g. `hidden sides: mesh ... (9810 vertices, key 9810 cc27940e, flags 259): 5097 new vertices, 849 pieces ... 19.0 ms on the worker thread; vertex ring N bytes` (the build runs on a thread of its own since ticket 34). A floating map adds `hidden sides: a floating map (ticket 34): base built; a turned view draws N new vertices and leaves out N of the game's N triangles, the Default View draws N new vertices`, or `base built without a cut-out mask (none found: run make install)`; a map whose base is too big for the game's frame allocator adds `hidden sides: the turned view's N new vertices (X MB a frame) are more than the game's frame allocator leaves room for (12 MB): drawn as at the Default View, without the floating base` (none of the game's maps does). After 600 frames in each view, a map adds its per-frame cost: `hidden sides: mesh ..., turned view: over 600 frames, new faces re-lit on N, X ms a frame on average`. Each camera object View build is given adds a line once (`yaw: View build used camera slot N`), each change of the camera the frame's view comes from adds `yaw: frame view from camera slot N`, a Battle's start adds `yaw: battle camera activated (Battle start): Reset Camera`, each time the Yaw Offset comes to rest at a new value adds `yaw offset: N degrees`, each Camera Mode event adds a `camera mode:` line (on, off and why, Quarter Turn, `Free Turn (stick) let go at N degrees`, zoom, Reset Camera, tap passed on, each naming the device; a mouse Free Turn's line comes once the mouse has been still for 0.25 s), each read of the settings file adds a `settings:` line with the values in effect and a line per problem, each new caller of the camera input adds `camera mode: camera input called from RVA ...: Awaiting Input`, and each change of the quarter turn units are shown at adds `facing: units shown turned by N quarter turns`, the first update that finds the cursor hand's slot adds `facing: cursor hand in slot N, left as the game drew it`, followed by `map objects: N made to look their facing up again` when the Battle has map objects (ticket 18). The "switch" address is for `tools/memscan/hs.py`, which turns Hidden Sides off and on in the running game for before/after captures. It's an analysis aid, not a player setting.

With `TOR_ENV="TORFC_TRACE_PAN=1"` on `tor.sh start` (analysis, ticket 47), each frame of a left-stick pan adds a `pan:` line: the clamped shift, the target, the stock forward, the pivot and the box on screen the clamp used; the first one adds the map's box. `analysis/ticket47/measure.py` reads them. On a turned view the first pan on a map adds `keep view: the map's shape for the pan's box on a turned view: N points ...` (ticket 47). With the trace, each pan frame on a turned or tilted view also adds `pan: outline: middle D from the map, after the game's shift D'` (ticket 68). Without it, the start adds `keep view: mode 4's scale at RVA ...; a turned view's pan stops at the map's outline` (or, if the scale isn't found, that the pan stops at the map's box as before), the first three turned pan frames add `keep view: pan move X along the push ...; the outline's model says X` (the two should match), and each time a turned pan reaches the map's edge adds `keep view: pan held at the map's outline at N degrees ...` (the first 60).

A player's turn (ticket 72) adds `ground: turn about the cursor (X, Z), its top at H, from N degrees (pivot ...)` when it starts and `ground: turn about the cursor (X, Z) ended at N degrees (from N): N frames, the battle camera moved (dx, dy, dz)[, held at the map's outline]` once the turning has stopped for a quarter second (or a pan, the Tilt or the game's own move ends it); the start adds `ground: battle global at RVA ...: a player's turn is about the cursor`. Each time the turn's slide reaches the map's edge adds `keep view: turn about the cursor held at the map's outline at N degrees ...` (the first 60). `analysis/ticket72/track.py` reads the cursor's place on screen from the running game (the cell, its height from that log line, the frame's matrix `0xce1bf0`) during a turn.

The fade (ticket 67, below) adds `fade: battle global at RVA 0xd6ab80 (analysis copy: 0xd6ab80), unit vtable RVA 0x687e58 (0x687e58), draw-list callback RVA 0x3a25f0 (0x3a25f0) hooked; switch at ...` at start (or, if those aren't found, `...; no Figures (walls and houses still fade)`), `fade: N Pieces on N of the map's W x D cells, N more ground (N triangles fade with them, N caps, N side caps); X ms on the worker thread` once per map (N more ground: the Pieces ticket 82's ground test made ground), a `fade: N Pieces fading at X degrees (N units, N Figures)` line each time that set changes, and once `fade: a Figure's draw records (analysis, id(payload)): ...` (the render commands a unit's draw writes). The switch address is for `tools/memscan/fade.py`, which reads the fade's numbers (Pieces fading, those fading only by the hold and the fading set as bits, faded triangles drawn and left out by the one layer, Figures, the decisions made, the frame's and the decision's ms) and sets its fields in the running game, `on=0` for before/after captures, `hold=0` and `side_caps=0` for ticket 76's two; its docstring lists them. It's an analysis aid, not a player setting. Ticket 66's probe (`blend_probe.c`, `blend_probe.py`) is gone: the fade grew out of it.

## Painted tiles (ticket 19)

- The user's edits from `tools/editor` live in the repo as `mod/edits/*.txt`, one file per mesh. Variants of a map with the same mesh (`_t00`, `_t20`, ...) share one file, named after the first of them. The mod reads them from a folder `tor-free-camera-edits` next to the DLL. `make install` copies them there, and the release zip carries the same folder (`tools/package.sh`, with Windows line endings). Both run `tools/editor/meshes.py check` first.
- When a map's Hidden Sides are built (once per map), the mod reads every `*.txt` in that folder and applies the one whose `mesh` line matches the loaded mesh: its vertex count and `hs_mesh_sum`. The log says so: `hidden sides: bg003_01_c0_t00.txt: 23 painted tiles applied, 0 found no new face`. A malformed file is skipped with its line number in the log.
- **Cut-out masks (tickets 34 and 46):** the same folder holds `cutout-COUNT-SUM.bin` for each mesh whose new faces depend on it (the floating maps', ticket 34, and those where a wall would otherwise take a see-through tile, ticket 46), which texels of its atlas the game cuts out, a bit a texel (256 KB). `meshes.py export` makes them from the game's map files, so `make install` and `tools/package.sh` run it with the editor's Python (`tools/editor/python.sh`, which has Pillow). The mod reads the one for the mesh it builds; one of the wrong size is ignored with a log line.
- **Story rooms (ticket 40)** get no Hidden Sides and no painted tiles: the game draws them as it does without the mod. The export finds them by the painted picture in their map file and writes `story-rooms.txt` into the folder, a `story room` line and one `mesh` line per story-room mesh; their files in `mod/edits/` are kept but left out. The log says, once per mesh: `hidden sides: mesh ... (2100 vertices, key 2100 6010d14f): a story room (story-rooms.txt): drawn as the game draws it, no Hidden Sides built, no painted tiles applied`. This holds in every `hs.py` mode. Details: [tools/editor/README.md](../tools/editor/README.md#story-rooms).
- Edits apply on top of today's generator only. `tools/memscan/hs.py noedits` shows the generator alone, for before/after captures; `on` reads the folder again, so a changed file can be tried without restarting.
- **The key holds in the game** (checked at Almorica, 2026-11-28): the mesh the game loads is the file's, positions, normals and UVs byte for byte; only the colours differ, because the game animates them, and `hs_mesh_sum` reads positions only.
- **Analysis:** with `TOR_ENV="TORFC_DUMP_MESHES=1"` on `tor.sh start`, each mesh built is also written next to the DLL as `tor-free-camera-mesh-COUNT-SUM.bin` (36-byte vertices), to compare with the map files offline. The log line of each mesh shows its key (`key 9810 cc27940e`).

## Walls and houses fade (ticket 67)

- A turned view fades the walls and houses that hide walkable ground, so the player sees as much of the map as possible (ticket 81): [ADR 0008](adr/0008-walls-and-houses-fade-by-pieces.md) gives the approach, `mod/src/fade.c` the details. Nothing is set per map.
- **Pieces.** Once per map, from its shape alone (on the Hidden Sides build worker): each cell's height is its uppermost top; the height field is opened over 7 x 7 cells (minimum, then maximum); cells standing 2 or more steps above their opening make the Pieces (side-touching cells, one Piece). Walkable raised ground is not a Piece (ticket 82, ticket 71's ground test): starting from the ground beside a Piece, step onto its cells without ever stepping up (0.05 step of slack), at most 2 cells in; a Piece reached on two thirds of its cells is ground, whole, and stays solid. That keeps terraces, raised floors and cliff rims solid, and also the odd stretch of wall whose top is a walkway level with the ground beside it (the user's Q50). A Piece fades from the lowest top beside it, rounded down to a whole step. Plain terrain is never a Piece.
- **What fades.** In a turned view, every Piece that hides walkable ground, wherever the cursor and the units are: every Piece with a face toward the eye, 2 or more steps above a cell's top, in front of at least 2 of the 5 points on the top of any cell with one (its middle and four points 0.3 from it diagonally), not in that cell's own column, and not for its own cells. Each fades to 50% over 0.2 s; only its nearest layer is drawn, so the walls behind it don't add up. The faded layer keeps the depth test, so solid map in front of it still hides it, and writes no depth, so units behind it draw whole (render flags 0x02 and 0x01, [camera-code.md](camera-code.md#render-flags), ticket 73). While it fades a dark flat cap closes it where the fade starts, and dark side caps close its sides where it meets ground that stays solid higher up (ticket 76: without them the faded Piece opens a window into the ground and the backdrop shows). A Piece that stops hiding keeps fading until the view has turned 10° past where it last hid, either way round, so a turn doesn't make it blink (ticket 76). At exactly 0° (the game's own view) nothing fades.
- **Figures.** A unit still hidden after that (by terrain or the part of a Piece below its fade) is drawn a second time at 35% with no depth test, at every angle including 0°.
- **Cost.** The decision depends on the view alone, so it runs only on a frame where the view has changed: rays through a grid of the Pieces' faces, skipping the Pieces already fading (ticket 81; offline 0.28 ms on average over all 266 maps, at most 2.3 ms; in the game at most 3.4 ms, on the hillside town `bg000_50_c0_t00`; with ticket 82's ground test, at most 1.7 ms there). The Figures' test runs when the view or a unit changes. Nothing at rest; 60 fps at rest and while turning.

## Effects behind walls (ticket 21)

- The game draws its effect quads (the braziers' halos at Almorica, spell glows) with no depth test, facing the Default View. In the Default View nothing ever stands between the camera and an effect, so it never mattered. Once the view is turned, a halo whose brazier is behind a wall showed through the wall.
- `mod/src/glow.c` redirects the effect renderer's quad call. When the frame's view is turned, it casts a ray from the effect's emitter (the translation of the world matrix the renderer just recorded) toward the eye. The ray is tested against the loaded map mesh and its Hidden Sides, counting only faces turned toward the eye.
- While the ray is blocked, the effect fades out over 0.12 s (its vertex colour scaled), and it fades back the same way. With no turn the call goes through untouched.
- The quads still face the Default View, so an effect seen from a turned view looks squashed. Making them face the turned camera is a possible follow-up (ticket 21, option 2).

## Camera Mode (tickets 08, 10, 38, 64 and 65)

Defaults; every binding, speed and invert is in the settings file below. The camera turns freely and rests at any angle, and tilts a little, as in Triangle Strategy ([ADR 0007](adr/0007-free-turning-as-in-triangle-strategy.md), which replaced ticket 38's Quarter Turns only).

| Device | Does |
|---|---|
| Controller | Hold L2 while the game is Awaiting Input. Right stick held left/right: a Free Turn that way, faster the further the stick leans (`stick_turn_speed` at full tilt), and the view stays exactly where the stick is let go. A quick flick (let go within 0.2 s): a Quarter Turn, eased on to the next Quarter Angle that way; a flick during a turn adds to it, so two quick flicks end 180° round. With `flick_quarter_turn = false` every push is a Free Turn. Right stick up/down: the Tilt (ticket 65), held smoothly from the game's 30° up to 45°, faster the further the stick leans (`stick_tilt_speed` at full tilt); up raises the camera. D-pad up/down: the game's zoom, one step a press (it was the right stick's up/down until ticket 65). L3: Reset Camera (the turn to 0°, the Tilt to 30°). Nothing else reaches the game. A quick L2 tap (under 0.25 s, nothing else touched) reaches the game as an L2 press when it's let go. |
| Keyboard and mouse | R / T: a Quarter Turn left / right while Awaiting Input. F: Reset Camera, at any time. Hold Tab while Awaiting Input: moving the mouse left/right is a Free Turn (`mouse_turn_speed` degrees a pixel), up/down tilts (`mouse_tilt_speed` degrees a pixel; up raises the camera), the wheel steps the game's zoom, and no key, button or mouse movement reaches the game. The game keeps seeing the pointer where it was; the real pointer is parked mid-window meanwhile (so a pointer left at a screen edge can still move every way) and put back when Tab is let go. |

**A player's turn is about the cursor** (ticket 72): a Free Turn (stick or Tab + mouse), a flick or R / T turns the view about the vertical through the cursor's cell, so the cursor keeps its place on screen; the view swings round it. The mod does it by sliding the game's own camera as a pan would, so after the turn the game's camera is where you are looking and Reset Camera turns back to 0° over that spot ([ADR 0002](adr/0002-yaw-through-the-game-camera.md), `mod/src/ground.c`). Where the middle of the screen would leave the map, ticket 68's outline limit holds it and the cursor slides. With no cursor on the map, Reset Camera, the Tilt and `yaw.py` turn about the middle of the screen as before.

**The Tilt** (ticket 65) is held at any Yaw Offset until changed or reset; a Battle's start resets it as well. It tilts the same turned copy of the camera that the Yaw Offset turns (`mod/src/yaw.c`): about the horizontal axis through the pivot square to the line of sight, before the yaw, so it means the same on screen at every angle, and the game's own billboards, cursor following, pan clamp and ground pivot follow it as they follow the yaw (`keep_view.c`, `ground.c`). Tilting moves the pivot onto the ground, as a pan does. In a Bird's-eye View the Tilt doesn't apply and the stick or mouse can't change it (the log says `tilt left as it is: not the Default View at rest`). **A Preset View step keeps the held Tilt:** the step into a Bird's-eye View rises from it to the game's own overhead tilt, and the step back comes down onto it again. At 30° the view is exactly as before ticket 65.

At an angle between the Quarter Angles, units and Map Objects show their nearest facing, switched 5° past halfway ([ADR 0004](adr/0004-unit-facing-by-rotating-the-sprite-direction-tables.md)); a Bird's-eye View turns by the nearest Quarter Angle; Camera-relative Input picks the grid direction nearest the pressed screen direction. In the Default View the ties fall on the Quarter Angles themselves, where the grid runs diagonally, and the stock game's choice there is kept 5° either side (`cursor.c`), so a view left a degree or two off a Quarter Angle moves the cursor as that Quarter Angle does.

How it works: the comments at the top of `mod/src/camera_mode.c` (controller, Awaiting Input, zoom) and `mod/src/kbm.c` (keyboard and mouse). Ticket 06's debug keys (`[ ] \`) are gone. The Yaw Offset is a float right after the marker `TORFC-YAW-OFFST` in the DLL's data (its address is in the log): `flatpak-spawn --host python3 tools/memscan/yaw.py [DEG]` reads it or sets any angle in the running game, for checks and captures (ticket 64). The Tilt is a float right after `TORFC-TILT-DEGS` (its address is in the same log line): `flatpak-spawn --host python3 tools/memscan/tilt.py [DEG]` reads it or sets it (30 to 45; ticket 65). Log lines: `camera mode: tilt (stick) let go at 45.0 degrees`, `tilt (mouse) ...`, `tilt: 45.0 degrees` once it has rested 0.25 s, `zoom up (d-pad)`, and `ground: tilt ...` when tilting moves the pivot. With the harness, keys go through `tor.sh key` (e.g. `tor.sh key r`, `tor.sh key t`; for a held key, `tor.sh xdo keydown Tab` ... `keyup Tab`), the mouse through `tor.sh xdo mousemove_relative -- DX 0` and `click 4` / `click 5` for the wheel.

## Settings file

`tor-free-camera.ini`, next to the DLL in the game folder. It's the player's file: the release zip doesn't ship it, so unzipping an update over an install never replaces it, and the mod never changes, reorders or removes a line of it ([ADR 0011](adr/0011-the-players-settings-file-is-never-overwritten.md)). If it's missing, the mod writes it with the defaults and a comment on each entry (`mod/tor-free-camera.ini`, embedded in the DLL). On start, if an existing file lacks entries this version knows, the mod appends them at its end, after a blank line and `; added by <version>`, each with its comment from the defaults and under its section's header (a second `[camera]` etc. is fine: the reader takes a section that appears twice; no header when the file already ends in that section). The new lines take the file's line endings. The whole file is written beside it as `tor-free-camera.ini.new` and renamed over it, so a crash leaves the old file or the new one; a complete file is never written to, and only the start appends, so the reload doesn't loop. The log says `settings: tor-free-camera.ini lacked N entries this version knows; added at its end: ...` (ticket 85). It's read again within a second of any change, so edits take effect in the running game. Each entry is checked on its own: a bad value, an unknown name or a line that isn't `name = value` keeps the default for that entry, and the log says which line and why. If two keyboard actions share a key, or the controller's two buttons are the same, those bindings go back to their defaults. `settle_degrees`, gone in ticket 38 and not back with the Free Turn (the view stays where it's let go), is skipped without a word, so an older file still loads cleanly. A file written between tickets 38 and 64 lacks the turn speeds, `flick_quarter_turn` and `invert_mouse_turn`; one written before ticket 65 (the 0.1.0 release's) lacks the tilt entries and `flick_quarter_turn`; they're appended at the next start. `invert_stick_zoom` (its name before the zoom moved to the D-pad) is read as `invert_dpad_zoom`, and counts as present: `invert_dpad_zoom` isn't appended beside it. An entry commented out counts as missing. Code: `mod/src/settings.c`. Offline checks under Wine, no game needed: `python3 tools/settingstest/run.py` (fresh install, older files, the reload, a folder it can't write to).

| Section | Entry | Default | |
|---|---|---|---|
| `[camera]` | `stick_turn_speed` | 120 | Free Turn with the stick, degrees a second at full tilt (1 to 1000) |
| | `mouse_turn_speed` | 0.25 | Free Turn with the mouse, degrees a pixel (0.01 to 10) |
| | `flick_quarter_turn` | true | A quick flick of the stick is a Quarter Turn; false: every push turns freely |
| | `invert_stick_turn`, `invert_mouse_turn` | false | Reverse each turning direction (Free Turns and Quarter Turns alike for the stick) |
| | `stick_tilt_speed` | 30 | The Tilt with the stick, degrees a second at full tilt (1 to 1000); the whole range is 15° |
| | `mouse_tilt_speed` | 0.1 | The Tilt with the mouse, degrees a pixel (0.01 to 10) |
| | `invert_stick_tilt`, `invert_mouse_tilt` | false | Reverse each tilting direction (up raises the camera) |
| | `invert_dpad_zoom`, `invert_wheel_zoom` | false | Reverse each zoom direction (`invert_dpad_zoom` was `invert_stick_zoom`, still read) |
| `[controller]` | `camera_mode` | LT | Any of A B X Y LB RB LT RT Back Start L3 R3 Up Down Left Right |
| | `reset_camera` | L3 | Same names |
| | `camera_stick` | right | `right` or `left` |
| `[keyboard]` | `camera_mode` | Tab | A–Z, 0–9, F1–F12, Tab, Space, Enter, Backspace, Insert, Delete, Home, End, PageUp, PageDown, arrows, Numpad0–9, symbol names (Minus, LeftBracket...), MouseMiddle, Mouse4, Mouse5, or None |
| | `quarter_turn_left`, `quarter_turn_right` | R, T | Same names |
| | `reset_camera` | F | Same names |

## How the mod finds the game's code

- **Waiting for decryption.** `DllMain` runs while the game's code is still encrypted. It only redirects one slot of the exe's import table: `_initterm_e`, which the C runtime's startup always calls once, early. The first call to it from `.text` means decryption is complete, and none of the game's own initializers has run yet. That is where the mod does its setup, and where later tickets install their hooks. The full explanation is at the top of `mod/src/dllmain.c`.
- **Why not an earlier import.** `GetSystemTimeAsFileTime`, from `__security_init_cookie`, comes earlier in the analysis copy. But it never fires at run time, because the loader has already set the cookie through the load config.
- **Byte patterns, never addresses.** Hook points are found with `scan()` (`mod/src/scan.h`). Each pattern must match exactly once in the decrypted `.text`. Wildcard (`??`) every RIP-relative displacement, since those change when the game is rebuilt. To check a pattern against the analysis copy, scan `analysis/TOR.unwrapped.exe`'s `.text` section: one match is expected there, and none in the still-encrypted `analysis/TOR.exe`.
- **The RVAs in the log** are relative to the exe's load address, so they can be compared directly with the analysis copy, wherever Wine placed the exe.
- **Turning is all or nothing (ticket 84, [ADR 0009](adr/0009-turning-is-all-or-nothing.md)).** Each part's install says in the log whether it started. The parts a turned view needs start first. If one of them didn't, the log says `camera mode: off for this session: hidden sides could not start (...)` and a `parts: without hidden sides: ...` line for each: the pad and the keys pass through untouched (the settings file is still read), the Yaw Offset stays 0, so the needed parts that did start change nothing, and the extras are left out: the game plays as stock. Otherwise each extra starts on its own, as before. The last line is `parts: all 13 started` or `parts: N off: ...`. The split is the table in `mod/src/parts.c`; the Version Notice's count (ticket 83) reads it.

| Needed | Its patterns | A turned view without it |
|---|---|---|
| yaw | View build, frame camera (and its View build call at `+0x9b`) | no turned view at all; without the call, unit facing and placement aren't told the frame's view |
| hidden sides | group draw | open backs of walls and cliffs |
| facing | sprite bank | units face the wrong way |
| placement | unit sprite offset | units stand off their cells |
| cursor | cursor move, facing choice | the cursor (and the facing choice) go the wrong way on screen |
| keep view | camera update and screen box (the pan), the cursor move's eye-from-view call (the cursor following), the view step's clamp, keep-on-screen | the camera's own moves go the wrong way on screen, and where the game corrects them they feed themselves: the pan ran to 1e14 at 180°, the cursor following off the map after a few presses, a view step 23 cells off it (tickets 22, 41, 43). Keep-on-screen hasn't been seen running, but it works as the cursor following does, so it counts too |
| kbm | `PeekMessageW`, `GetCursorPos` imports | no keyboard and mouse Camera Mode |
| camera mode | pad poll, camera input, the pad poll's `XInputGetState` call | no controller Camera Mode |

| Extra | Its patterns | A turned view without it |
|---|---|---|
| fade (Figures) | battle getter, unit constructor, draw-list callback | no Figures; walls and houses still fade (their Pieces come with Hidden Sides) |
| cursor hand | cursor hand | the hand is mirrored at 90° and 270° (ticket 45) |
| map objects | draw-list queue, constructor, set-direction | Map Objects keep their Default View facing |
| ground | battle getter (the same pattern as the fade's) | a player's turn is about the middle of the screen, not the cursor |
| glow | effect quad call, world matrix | effects show through walls |

Not counted as parts, since each has a fallback that keeps a turned view whole: the vertex ring (draws not split; the largest, 10.9 MB, fits the 32 MB ring) and mode 4's scale (a turned pan stops at the map's box, as before ticket 68).
- **Test builds.** `tools/break-builds.sh [names]` builds one DLL per part into `build/break/`, each with that part's pattern broken as a game update would break it (`TORFC_BREAK=text mod/build.sh`: a pattern or import name holding the text finds nothing; nothing in `mod/src` changes). It first checks that each text hits exactly the patterns its line names.

| Hook point | Pattern in | RVA in the analysis copy | What it is |
|---|---|---|---|
| Pad poll | `PAD_POLL_PATTERN` in `dllmain.c` | `0x10a420` | Reads pads 0–3 with `XInputGetState` into a table at RVA `0xfc5910` (stride `0x14`) |
| View build | `VIEW_BUILD_PATTERN` in `yaw.c` | `0x28b200` (entry; its first 15 bytes move to a gateway) | Turns a camera object into the view matrix. The mod hands it a turned copy of the battle camera ([ADR 0002](adr/0002-yaw-through-the-game-camera.md)). |
| Frame camera | `FRAME_CAMERA_PATTERN` in `yaw.c` | `0x28b700` (the `lea` at `+0x1d`, the View build call at `+0x9b`) | Picks the active camera from the array of five. Only read: its `lea` gives the battle camera's address, and the return address of its View build call tells the hook which call builds the frame's view. |
| Cursor move, facing choice | `CURSOR_MOVE_PATTERN`, `FACING_CHOICE_PATTERN` in `cursor.c` | `0x35f110`, `0x36bf50` (entries; 7 and 6 bytes move to gateways) | The only readers of the cursor direction bits. While each runs, the mod turns the pressed direction by the quarter turns the view is turned, then puts the game's bits back (ticket 09, [camera-code.md](camera-code.md#cursor-directions)). |
| Unit sprite offset | `SPRITE_OFFSET_PATTERN` in `placement.c` | `0x35fcc0` (the `movaps` at `+0x1f`, operand at `+0x22`) | Works out the world offset every unit and sprite prop is drawn with. The mod points its load of a reference direction at its own copy, turned by the Yaw Offset, so units and props stand on their cells (ticket 15, [camera-code.md](camera-code.md#unit-placement)). |
| Sprite bank | `BANK_USER_PATTERN`, `BANK_LOADER_PATTERN` in `facing.c` | `0x3423b0` (`lea` at `+0x10`), `0x2d9ca0` (slot count at `+0x16`) | Only read: where the sprite data lives, so unit facing can turn with the camera ([ADR 0004](adr/0004-unit-facing-by-rotating-the-sprite-direction-tables.md)). |
| Cursor hand | `HAND_USER_PATTERN` in `facing.c` | `0x35f8c9` (`lea rcx` at `+0x09` gives the hand's sprite, RVA `0xd6ad40`) | Only read: the bank slot the hand uses, left out of the turned tables so the hand isn't mirrored at 90° and 270° (ticket 45). |
| Draw-list queue, map objects | `QUEUE_PATTERN`, `CTOR_PATTERN`, `SET_DIRECTION_PATTERN` in `map_objects.c` | `0x3a2610` (entry; 5 bytes move to a gateway), `0x35dd70` (vtable `lea` at `+0x0e`), `0x2e0cd0` | Queues the units and map objects for drawing each frame. When `facing.c` has rewritten a direction table, the mod sets each map object's animation again through the sprite's set-direction, so bushes, rocks and stands (one keyframe that never ends) show their turned facing too: mirrored at 90° and 270° (ticket 18, [camera-code.md](camera-code.md#map-objects)). |
| Window messages, pointer | `PeekMessageW`, `GetCursorPos` imports, by name | slots `0x65b790`, `0x65b6a0` | The game's main loop takes its keyboard and mouse messages with `PeekMessageW`; the mod turns those it takes into `WM_NULL`. In Camera Mode, `GetCursorPos` returns where the pointer was when it began (ticket 10). |
| Pad read | `XInputGetState` import, found through the pad poll's `call` at `+0x44` | slot `0x65b9a0` | The only way the game reads the pad. The mod redirects the slot and filters the state for Camera Mode (ticket 08). |
| Camera input | `CAMERA_INPUT_PATTERN` in `camera_mode.c` | `0x3a7cc0` (entry; 10 bytes move to a gateway) | The game's per-frame right-stick view step and zoom, run only while the player can move the camera. The mod counts its calls: that's Awaiting Input. Its `mov r14d,[input word]` at `+0x1c` gives the word whose zoom bits the mod sets for the wheel ([camera-code.md](camera-code.md#pad-input-and-awaiting-input)). |
| Effect quads | `QUAD_CALL_PATTERN`, `WORLD_PATTERN` in `glow.c` | `0x50c94f` (the patched call at `+0x1c`), world matrix `lea` at `0x50c6f7` | The effect renderer's quad call (helper `0x4aa270`) and the world matrix global `0xf34600` it records per emitter. The mod skips or fades quads the map hides from a turned view (ticket 21). |
| Map group draw | `GROUP_DRAW_PATTERN` in `hidden_sides_hook.c` | `0x37d6aa` (the patched call at `+0x2c`) | Records the vertex pointer and draw for each group of the map mesh. The mod draws the Hidden Sides after it ([hidden-sides-build.md](hidden-sides-build.md)). |
| Battle object | `BATTLE_PATTERN` in `fade.c` | `0x345180` (getter: `lea rcx, [0xd6ab80]`) | Only read: the battle object (pointer at `+0x1b0` of the global) holds the draw-list manager (`+0x1b40`) the fade finds the units in, for the Figures. The cursor's cell (`+0x1cc0`) is no longer read (ticket 81). |
| Unit constructor | `UNIT_CTOR_PATTERN` in `fade.c` | `0x33d4c0` (vtable `lea` at `+0x2f`) | Only read: the unit vtable (`0x687e58`), which tells units from other draw-list objects. |
| Draw-list callback | `LIST_DRAW_PATTERN` in `fade.c` | `0x3a25f0` (entry; 7 bytes move to a gateway) | Draws one draw-list object (`rcx` the command context, `rdx` its entry). The fade calls it a second time for each Figure, with its depth state edited (ticket 67). |
