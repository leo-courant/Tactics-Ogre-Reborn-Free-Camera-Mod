# 09: Camera-relative Input

**What to build:** Cursor movement follows the screen at any Yaw Offset: pressing up moves the cursor up the screen, whatever the camera's angle, on both the D-pad and the keyboard. At a Yaw Offset of zero, movement is exactly as in the unmodded game.

**Blocked by:** 06

**Status:** done (2026-11-28)

- [x] At Yaw Offsets of about 45°, 90°, 180° and 270°, each direction moves the cursor in that direction on screen
- [x] Between grid-aligned angles, each direction picks the grid neighbour closest to that screen direction, consistently
- [x] Works for the D-pad and for the keyboard cursor keys
- [x] At a Yaw Offset of zero, cursor movement is unchanged from the unmodded game
- [x] Menus and other non-cursor uses of the directions are unaffected

## Result (2026-11-28)

Review page (private artifact): https://claude.ai/artifact/KmT5YvxRD8NGH1vbshAo46. How it works: `mod/src/cursor.c`; the game's side is in `docs/camera-code.md` ("Cursor directions"). Captures in `analysis/harness/` (gitignored): `t09-<angle>-<dir>` (D-pad at 0°, 45°, 90°, 180°, 270°), `t09-kb-*` (W/A/S/D at 270°), `t09-menu*`, `t09-ring*`, `t09-face-*` (facing choice at 270°).

- **Two readers, one fix:** the cursor directions are bits 2–5 of one word of input state, read only by the cursor move (`0x35f110`) and the end-of-turn facing choice (`0x36bf50`). Both map them by a rotation chosen by the view index and the Cursor Movement Style. The mod wraps both: during each call the pressed direction is turned back by q quarter turns, then the game's bits are put back.
- **q** comes from `yaw_view_degrees()` (ticket 07: the turn actually on screen, eased in and out of story lines, snapped in Bird's-eye View). It's the quarter-turn count that brings the game's choice nearest the pressed screen direction. A tie goes the way the stock game's does, so at every Quarter Angle the cursor behaves like the stock Default View: up goes up-right with Style A, up-left with Style B.
- **In the game:** at 0° the moves are the stock ones (up = up-right). At 45° up, right, down and left go straight up, right, down and left. At 90°, 180° and 270° each direction goes the way it does at 0°, on the turned grid. W/A/S/D match the D-pad. At 270° the facing choice turns Denam the way each direction points on screen. The battle menu and command ring move as before.
- **At 0°** q is 0 and the bits are never touched.
- **Saves:** byte-identical; game folder stock again.
- **Not tested:** Cursor Movement Style B and Bird's-eye Views with a turn (the maths covers both: Style B is Style A turned a quarter); the mouse path of the facing choice (it picks with the pointer, which ticket 06 showed follows the turned view).

