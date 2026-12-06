# 38: The camera turns in Quarter Turns only

**What to build:** Remove the Free Turn. The only way to turn the camera is the Quarter Turn, so the view only ever rests on a Quarter Angle (0°, 90°, 180°, 270°).

Decided by the user, 2026-12-06.

**Status:** done (2026-12-06), accepted by the user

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

- [x] Controller: each push of the camera stick left or right in Camera Mode turns the view one Quarter Turn; holding the stick gives one turn, not a continuous one
- [x] Two quick pushes end 180° round
- [x] Mouse movement with Tab held doesn't turn the view; the wheel still zooms
- [x] R / T and Reset Camera work as before
- [x] After any turn the log's `yaw offset:` line shows 0, 90, 180 or 270
- [x] An existing `tor-free-camera.ini` with the four removed keys loads with its other settings in effect
- [x] Nothing changes at Yaw Offset 0

## Built (2026-12-06)

- `camera_mode.c`: a push of the camera stick past `STICK_START` (0.5) that is more sideways than up/down calls `camera_quarter_turn` at once, from where the Yaw Offset is heading (`yaw_target_degrees`), so a push during a turn adds to it. The gesture then waits for the stick to come back inside `STICK_CENTRE` (0.3), as the zoom gesture already did. Gone: `FLICK_SECONDS`, the gesture's time, direction and base, `end_turn`, `camera_free_turn`, `camera_settle`, `off_by`, and the per-pad `dt`. Log: `camera mode: Quarter Turn to N degrees (stick)`.
- `kbm.c`: Camera Mode still puts the pointer back each frame and keeps every mouse message from the game; it no longer turns. Gone: the mouse turn, `SETTLE_PAUSE`, the settle on letting go, and `kbm_tick`'s unused `dt`.
- `yaw.c`/`yaw.h`: `yaw_turn_by` and `yaw_animating` had no caller left and went. The eased turn, the facing switch, the Bird's-eye nearest Quarter Angle and the `TORFC-YAW-OFFST` marker are unchanged.
- `settings.c`: an unknown name is logged as a problem (`settings: line N: unknown setting ...; ignored`) and counted, but the other entries still apply. The four removed names (`[camera]` `stick_turn_speed`, `mouse_turn_speed`, `settle_degrees`, `invert_mouse_turn`) are now accepted and skipped without a line, so an older file reads with 0 problems. The `settings: read` line no longer shows speeds or settle.
- Default `mod/tor-free-camera.ini`, `docs/mod.md` (controls, settings table, log lines), `GLOSSARY.md`, new `docs/adr/0005-quarter-turns-only.md`, linked from ADR 0004's "Quarter turns only". Also the player's `mod/dist/README.txt` (controls and settings), which still described the Free Turn.

## Tested in the game (2026-12-06, Almorica, Denam's turn, save 001)

Written as each check ran. Build: this ticket's source, built as `0.1.0-t38` into the scratchpad (not `build/`, which other agents share), installed for the session and removed after. The committed source differs from the tested build only in the default settings file's line endings: my edit had turned them to LF and they were put back to CRLF before the commit; that file is only written when the game folder has none, which this session didn't exercise. Pictures are in `analysis/harness/` (not in git).

- **The old settings file loads cleanly.** The game folder's `tor-free-camera.ini` was the one written before this ticket, with all four removed keys (`stick_turn_speed = 120`, `mouse_turn_speed = 0.25`, `settle_degrees = 10`, `invert_mouse_turn = false`). The log at start: `settings: read tor-free-camera.ini (0 problems): invert stick turn 0, stick zoom 0, wheel zoom 0; pad camera mode 0x10000, reset 0x40, right stick; keys camera mode 0x9, quarter turns 0x52/0x54, reset 0x46`. No line about the four keys.
- **Holding the stick gives one turn: passes.** L2 held, right stick held fully right for 2.5 s: one `camera mode: Quarter Turn to 270 degrees (stick)` 0.3 s after Camera Mode came on, `yaw offset: 270 degrees` 0.3 s later, and nothing more until `camera mode: off (button let go, after 3.75 s)`. The picture taken with the stick still held shows the view at 270° (`t38-c1-held.png`; before: `t38-0-start.png`).
- **Each push is one Quarter Turn: passes.** In one Camera Mode, three pushes right (0.15 s each, stick back to the middle for 0.7 s between) went 270 → 180 → 90 → 0, then one push left went to 90: each push one `Quarter Turn to N degrees (stick)` and one `yaw offset: N degrees` 0.3 s later (`t38-c2-push1.png` … `-push3.png`, `t38-c2-left1.png`).
- **Reset Camera with L3: as before.** From 90°: `camera mode: Reset Camera (controller)`, `yaw offset: 0 degrees` (`t38-c3-reset.png`).
- **Two quick pushes end 180° round: passes.** From 0°, two pushes right 0.16 s apart (each 0.08 s): `Quarter Turn to 270 degrees (stick)` at 08.797, `Quarter Turn to 180 degrees (stick)` at 08.963, then the only rest line `yaw offset: 180 degrees` at 09.332 (no stop at 270). Picture `t38-c3-double.png`, clip `t38-double-push.mp4` (5 s).
- **The stick's zoom and the L2 tap: as before.** Stick up then down in Camera Mode: `zoom up (stick)`, `zoom down (stick)`, and the view zoomed in (`t38-c4-zoom.png`). A 0.1 s L2 tap: `camera mode: off; tap (100 ms) passed to the game`.
- **Mouse movement with Tab held doesn't turn the view; the wheel still zooms: passes.** At 180°, Tab held, the mouse moved 1200 px right and 900 px left (with some down) in steps: the log shows only `camera mode: on (keyboard, while Awaiting Input)`, no Quarter Turn or `yaw offset:` line, and the picture is the same as before it (`t38-k1-mouse.png` against `t38-c3-double.png`). One wheel notch down: `camera mode: zoom down (wheel)` and the view zoomed out (`t38-k1-wheel.png`). The pointer is still held: moved 250 px with Tab held, `xdotool getmouselocation` still said 960, 540; with Tab let go the same move took it to 1210.
- **R / T and F (Reset Camera): as before.** F from 180°: `Reset Camera (keyboard)`, `yaw offset: 0 degrees` (`t38-k2-f.png`). R: 90 (`t38-k2-r.png`); T, T: 0 then 270 (`t38-k2-tt.png`); R, R pressed together: `Quarter Turn to 0`, `Quarter Turn to 90` 0.2 s apart, resting at 90 (`t38-k2-rr.png`).
- **An old file with the four removed keys loads with its other settings in effect: passes.** In the running game, the old file was rewritten with `invert_stick_turn = true` and the removed keys at other values (`stick_turn_speed = 400`, `settle_degrees = 30`): `settings: read tor-free-camera.ini (0 problems): invert stick turn 1, ...`. A push right from 90° then went to 180° (`t38-s1-inverted.png`), the other way from before. The file was put back as it was (read again with `invert stick turn 0`, 0 problems).
- **After any turn the log's `yaw offset:` line shows 0, 90, 180 or 270: passes.** All 14 `yaw offset:` lines of the session: 0 five times, 90 four, 180 three, 270 two; no other value.
- **Nothing changes at Yaw Offset 0: passes, as far as a session can show.** This ticket changes only input handling; View build still goes through untouched at 0 (`yaw.c`, unchanged there). Back at 0° after all the turns (zoom put back with one wheel notch up, then F), the picture matches the first one of the session (`t38-0-end.png` against `t38-0-start.png`; the only visible change is the yellow hover square under the mouse pointer, which the game draws once it has seen the mouse move). In Gameplay Mode at 0° the right stick still steps the game's own Preset Views and back, with no `camera mode:` line (`t38-0-gameplay-step3.png`, `t38-0-gameplay-back2.png`).
  - Seen on the way, not this ticket's: right after the mouse had moved outside Camera Mode, the game ignored two right-stick pushes (`t38-0-gameplay-step.png`, `-step2.png`); after one D-pad press it stepped as usual. That looks like the game switching between mouse and pad input; Gameplay Mode's pad path is unchanged here. Not compared with the stock game.
- Sheets: the four angles reached by pushes (`t38-angles-sheet.png`: 0°, 270° with the stick held, 180°, 90°), and the two quick pushes as frames 1/15 s apart from the clip (`t38-double-push-frames.png`: one sweep of 180° in about half a second, no stop at 270°).

Preview for the review (private, plain page with the pictures and the clip): https://claude.ai/artifact/43kS6cSFHtQKcwz5vDQgWk

## State left (2026-12-06, 12:30)

The game is stopped, `dinput8.dll` is gone from the game folder (`tor-free-camera.ini`, back to its content before the session, and `.log` are still there), saves unchanged (hashed before and after). `build/dinput8.dll` was not rebuilt; `mod/build.sh` gives this ticket's build. Steam was left running.

## Comments

- 2026-12-06, the user: "38 is good". Accepted.
