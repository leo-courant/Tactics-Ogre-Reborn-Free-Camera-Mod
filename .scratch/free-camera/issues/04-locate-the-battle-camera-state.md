# 04: Locate the battle camera state

**What to build:** Find where the game keeps its battle camera, so the mod can add a Yaw Offset through the game's own camera. Locate the camera's angle, target and zoom values in memory by watching them change while stepping Preset Views and zooming; trace the code that writes them each frame and the code that snaps the view back; and pick byte patterns for the hooks the mod will need. Then decide between turning the game's camera and rotating at render level, and record that as ADR 0002.

**Blocked by:** 02, 03

**Status:** done (2026-11-27)

- [x] The memory location and meaning of the camera's yaw (or equivalent), target point and zoom are documented, with how they were confirmed
- [x] Writing a changed yaw value in a running Battle visibly turns the view, shown in a screenshot
- [x] The function(s) that compute the camera each frame and that snap it back are identified in the analysis copy
- [x] Byte patterns for each hook point are recorded and found uniquely in the running game
- [x] ADR 0002 records game camera or render level, and why
- [x] ~~If this proves too big for one session, split it~~ Not needed: done in one session

## Result

Full write-up: `docs/camera-code.md`. Decision: `docs/adr/0002-yaw-through-the-game-camera.md`.

- **Yaw isn't stored as an angle.** The camera is an orthographic look-at camera: a global camera object (RVA `0xce1c30`: eye `+0x00`, up `+0x60`, target `+0x90`, mode `+0x18d`, forward `+0x1a0`, zoom `+0x108`). Each Preset View is one direction in a writable table (RVA `0xce2ea0`). The current and player-chosen views are layered indices in a view controller (RVA `0xd6abb0`). All three were checked in the running game.
- **Confirmed by writing.**
  - Turning the eye 90° about the target turns the view at once (`c4-before.png`, `c4-after.png`). The map's back side is modelled and textured, and the sprites draw.
  - Turning the table's Default View entry makes the game animate into a turned view by itself (`c4-demo.mp4`).
  - Screenshots and the clip are in `analysis/harness/` (gitignored).
- **Code found:**
  - camera update `0x2914a0`
  - SetLookAt `0x292370`
  - eye from view `0x290e20`
  - ChangeView `0x3988e0` and SetPlayerView `0x397a60`
  - View build `0x28b200`
  - **Snap-back** is the battle jobs setting layers in the view controller: `0x397930` forces the Default View, `0x3979c0` restores the player's view, and `0x3977a0`/`0x397830` set and clear the action layer.
  - The Snap-back and its restore were watched in the game: the left Bird's-eye View went to Default for the AI turns and came back on Denam's next turn.
- **Patterns:** 10 hook points, each matched once in the analysis copy and once in the running game at the same RVA (list in `camera-code.md`). Eye from view has a byte-identical twin, so it has no unique pattern (not needed).
- **ADR 0002: the game camera.** Wrap View build and turn a copy of the camera about the target; leave the game's state alone. Rejected: render level (picking, sprites and cursor clamping wouldn't know), turning the table (the eye drifts up to twice as far, so blur and a lost map at 135–180°), and writing the eye (the chase modes lock up).
- **Tools** (analysis only, not shipped): `tools/memscan/` holds
  - memscan (snapshot, diff, read, write, pattern scan; built by `build.sh`);
  - gdb helpers `watch.sh`, `brk.sh` and `trace.sh`;
  - `mkpattern.py`.
- **For later tickets:**
  - 05: the 90° shots already show the hidden sides modelled and textured on this map.
  - 06: confirm the View build hook, and check the one unexamined look-at at `0x411520`.
  - 09: the D-pad mapping branches on the view index in `0x35f110`.
  - 07: Snap-back is the layer stack, so the Yaw Offset rides on top unchanged.
- **Game folder:** stock throughout (no mod DLL). No save was written.
