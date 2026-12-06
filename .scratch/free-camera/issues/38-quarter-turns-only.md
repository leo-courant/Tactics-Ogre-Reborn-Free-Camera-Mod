# 38: The camera turns in Quarter Turns only

**What to build:** Remove the Free Turn. The only way to turn the camera is the Quarter Turn, so the view only ever rests on a Quarter Angle (0°, 90°, 180°, 270°).

Decided by the user, 2026-12-06.

**Status:** in progress (2026-12-06)

## Why

- Unit sprites are drawn for four facings (front, front mirrored, back, back mirrored). At a Quarter Angle the mod shows each unit the facing that matches the turned map (ADR 0004), so the picture is right.
- Between Quarter Angles no drawn facing matches. A Free Turn can stop there: today it settles onto a Quarter Angle only when let go within `settle_degrees` (10°) of one.
- The user chose to remove the Free Turn over keeping it with a forced settle. The view is then between Quarter Angles only during a Quarter Turn's 0.3 s animation, like the game's own view step.

## What changes

- **Controller, in Camera Mode.** Pushing the camera stick left or right past the turn threshold is one Quarter Turn that way, eased as today. The stick has to come back to the middle before the next one. Holding it does nothing more.
  - Quarter Turns still chain: a second push during the animation adds to the turn in progress.
  - Up/down (the game's zoom), L3 (Reset Camera) and the L2 tap replay stay as they are.
- **Keyboard and mouse.** R / T (Quarter Turn) and F (Reset Camera) stay as they are. In Camera Mode (Tab held) moving the mouse no longer turns the camera; the wheel still steps the game's zoom, and the pointer is still held in place.
- **Settings.** `stick_turn_speed`, `mouse_turn_speed`, `settle_degrees` and `invert_mouse_turn` go: from `settings.c`, the default `mod/tor-free-camera.ini` and the table in `docs/mod.md`. `invert_stick_turn` stays (it reverses the Quarter Turn's direction).
  - A player's existing file still has the removed keys. Reading it must not fail or reset the other settings. Check what `settings.c` does with a key it doesn't know and keep that quiet for these four.
- **Code.** `camera_free_turn`, `camera_settle`, the flick timing in `camera_mode.c` (`FLICK_SECONDS`, the gesture base) and the mouse turn and `SETTLE_PAUSE` in `kbm.c` go. `yaw_turn_by` goes if nothing else calls it.
  - Keep in `yaw.c`: the eased turn, the facing switch 5° past halfway (it now only matters during the animation), the Bird's-eye View's nearest Quarter Angle, and the `TORFC-YAW-OFFST` marker, which analysis tools use to set any angle.
- **Docs.**
  - `GLOSSARY.md`: remove **Free Turn**; say in **Quarter Angle** that these are the only angles the view rests at; add "Free Turn" to the words to avoid under **Quarter Turn**.
  - A new ADR for the decision (Quarter Turns only, and why: the sprites' four facings), linked from ADR 0004's "Quarter turns only" consequence.
  - `docs/mod.md`: the controls table, the settings table, the log lines (`Free Turn let go` goes).
  - The header comments of `camera_mode.c` and `kbm.c`.

## Not in this ticket

- Code that handles in-between angles for more than the animation (the blended sprite placement of ticket 15, `keep_view.c`'s correction at every degree, `ground.c`'s pivot). It still runs during the 0.3 s turn, so it stays. Simplifying it would be its own ticket.
- Whether keyboard Camera Mode (Tab) is still worth having with only the wheel's zoom left in it.

## Acceptance

- [ ] Controller: each push of the camera stick left or right in Camera Mode turns the view one Quarter Turn; holding the stick gives one turn, not a continuous one
- [ ] Two quick pushes end 180° round
- [ ] Mouse movement with Tab held doesn't turn the view; the wheel still zooms
- [ ] R / T and Reset Camera work as before
- [ ] After any turn the log's `yaw offset:` line shows 0, 90, 180 or 270
- [ ] An existing `tor-free-camera.ini` with the four removed keys loads with its other settings in effect
- [ ] Nothing changes at Yaw Offset 0
