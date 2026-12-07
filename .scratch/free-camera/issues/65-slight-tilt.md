# 65: A slight tilt, from 30° to 45°

**What to build:** At any turn, the player can raise the camera a little, from the Default View's 30° up to 45°, to peek past a wall or a terrace. It stays where they leave it, and Reset Camera puts it back.

Decided by the user, 2026-12-07, in ticket 57's interview (Q2, Q8, Q9). The user wants "a slight camera tilt to its fixed isometric position, for example to peek around a corner", not ticket 51's full range up to the Bird's-eye View.

**Blocked by:** 64 (the same input code).

**Status:** done (2026-12-07), accepted by the user

## Controls

- **Controller, Camera Mode:** right stick up/down tilts, smoothly. The game's zoom (three steps, unchanged) moves to the D-pad up/down while Camera Mode is held.
- **Keyboard and mouse:** Tab held + mouse up/down tilts. The wheel still zooms.
- **Reset Camera** (L3 / F, and a Battle's start) also puts the tilt back to 30°.
- **Settings:** tilt speed, and invert tilt on stick and mouse.

## Where to start

- Ticket 51's stopped attempt (30° to 84°) is kept unapplied in `analysis/ticket51/abandoned.patch`, with its in-game probes in `analysis/ticket51/checks.log`. Reuse what helps.
- Ticket 49 (Direction 2) explains why sprites need no work: the game rebuilds its billboards from the view's tilt every frame. Its numbers: a turned view hides 41% of the standable tops at 30° and 28% at 45°.

## Acceptance

- [x] The tilt holds at any value from 30° to 45°, at any turn, until changed or reset.
- [x] At 45°, at 90°, 180°, 270° and one diagonal:
  - units, map objects, the cursor hand and the AT label stand upright on their cells;
  - cursor following, the ground pivot, the pan limits and the Bird's-eye View after a pan still work.
  The ticket records how each was checked.
- [x] At 30° nothing changes from ticket 64's result.
- [x] The game's own Preset View steps (Camera: Rotate Left/Right) still work. What a step does with a held tilt is decided (the simplest thing that doesn't fight the player) and written down.
- [x] `docs/mod.md`, `GLOSSARY.md` and `mod/dist/README.txt` cover the tilt.
- [x] A plain preview page: Almorica 180° and `bg019_04` 180° at 30° and at 45°, with a short clip of the tilt: https://claude.ai/artifact/QLgbCs1RYeDCzTDJnBSNN6

## Built (2026-12-07)

- `mod/src/yaw.c`/`.h`: the Tilt, a float after the marker `TORFC-TILT-DEGS`, 30° to 45°. View build's turned copy of the camera is now turned by one rotation: the tilt about the horizontal axis through the pivot square to the stock line of sight, then the yaw (`yaw_camera_rotation`). The tilt each camera gets is scaled by how far its own tilt is from the Bird's-eye View's (whole in the Default View, none in a Bird's-eye View, in between during the game's view step) and by the turned context (story scenes untouched). With the tilt at 30° the rotation is exactly the old yaw (the pans below match ticket 64's to the hundredth). Reset Camera eases it back to 30°; a Battle's start or end sets 30° at once. New: `yaw_tilt_by`, `yaw_tilt_animate_to`, `yaw_tilt_degrees`, `yaw_camera_tilt`, `yaw_view_tilt`. Log `tilt: N degrees` once it has rested 0.25 s.
- `mod/src/keep_view.c`: the pan, the cursor following and the keep-on-screen push solve with the whole rotation (so a tilted view at 0° is corrected too); the pan's screen box takes all eight corners and the map's shape when the view is turned or tilted.
- `mod/src/ground.c`/`.h`: tilting moves the pivot onto the ground as a pan does (at once if the view was the game's own the frame before, otherwise eased on the tilting frames); "turned" there means a yaw or a tilt.
- `mod/src/camera_mode.c`/`.h`: in Camera Mode the camera stick's up/down tilts (a push mostly up or down past 0.3, speed `stick_tilt_speed` × u², u the lean past 0.2; up raises); the game's zoom moves to the D-pad up/down (one step a press). L3 resets the tilt too. In a Bird's-eye View the push is refused once with `tilt left as it is: not the Default View at rest`.
- `mod/src/kbm.c`: Tab + mouse up/down tilts (`mouse_tilt_speed` degrees a pixel). Found while testing: a pointer left at the top edge of the screen couldn't tilt up (no movement past the edge). The real pointer is now parked in the middle of the game's window during Camera Mode and put back on exit; the game still sees it where it was. This also fixes the same limit for ticket 64's mouse turn at the left/right edges.
- `mod/src/settings.c`/`.h`, `mod/tor-free-camera.ini` (CRLF kept): `stick_tilt_speed` (30), `mouse_tilt_speed` (0.1), `invert_stick_tilt`, `invert_mouse_tilt` (false); `invert_stick_zoom` renamed `invert_dpad_zoom`, the old name still read. The game folder's older file (no tilt entries, `invert_stick_zoom`) read with 0 problems and the defaults.
- `tools/memscan/tilt.py` (new, analysis only): reads or sets the Tilt in the running game.
- Docs: `GLOSSARY.md` (Tilt, Reset Camera), `docs/mod.md` (controls, the Tilt, settings, log lines, `tilt.py`), `mod/dist/README.txt` (controls, settings).
- **Preset View step with a held tilt (decided here, as the ticket asked):** the tilt is kept. The step into a Bird's-eye View rises from the held tilt to the game's own overhead view (which looks as stock), and the step back comes down onto the held tilt. Tilting does nothing while a Bird's-eye View shows. Nothing resets on its own, and the player never has to tilt again after a step.
- Not decided by the ticket, my reading: stick/mouse **up raises** the camera (toward looking down), as the ticket says "raise the camera"; both have an invert setting. A push picks turn or tilt by its larger axis when it starts (as ticket 51's design), so a turn doesn't drift the tilt.

## Tested in the game (2026-12-07, 21:34 to 22:00)

Build `0.1.0` from this commit's source (the same bytes rebuilt from the committed files: `analysis/ticket65/dinput8-tested.dll`), the user's `mod/edits/` exported as `make install` does. Muted, save 001. Two runs: Almorica; then `bg019_04_c4_t00` swapped in for Almorica's two map files (backed up, restored, hashes match `analysis/ticket65/bg-before.sha256`). The first run's build lacked only the pointer parking in `kbm.c` (added after the edge case below); the second run is this commit's bytes and checked the mouse again. Turns set with `tools/memscan/yaw.py` at rest; every tilt made with the real input. Pictures `analysis/harness/t65-*.png`, sheets `analysis/ticket65/s-alm-*.jpg`, logs `analysis/ticket65/mod-almorica.log`, `mod-bg019.log`, pans `analysis/ticket65/pans.txt`, scripts `analysis/ticket65/angle.sh`, `pan.sh`, `panmeasure.py`.

**Controls (log lines from `mod-almorica.log`):**
- L2 + right stick up 1 s: `ground: tilt from the game's own view: pivot to the ground at once`, `tilt (stick) let go at 45.0 degrees`, `tilt.py` reads 45.00; the view stays there (`t65-c-tilt45.png`). At 60% for 1.5 s: 41.2°; down 0.8 s at 70%: 35.6° (clip).
- L2 + D-pad down / up: `zoom down (d-pad)`, `zoom up (d-pad)`, the game zooms out and back in.
- Preset View step with 45° held (right stick right, outside Camera Mode): the game's Bird's-eye View, as stock (`t65-c-bird.png`); L2 + stick down there: `tilt left as it is: not the Default View at rest`, tilt still 45; right stick left: back to the Default View at 45° (`t65-c-back.png`, the same picture as before the step). The battle menu's Camera: Rotate makes the same view step (ChangeView); not run separately.
- Tab + mouse 100 px down from 45°: 35.0°; left 160 px: Free Turn to 320°. From 30° (pointer at the middle of the screen), 120 px up: 42.0°, then 60 px down: 36.0°. F: `Reset Camera (keyboard)`, yaw 0, tilt 30. L2 + L3 from 302° and 45°: `Reset Camera (controller)`, 0° and 30°.
- Edge case found: with the pointer at the top edge (y = 0), Tab + mouse up did nothing in the first run. With this commit (second run): the pointer at (960, 0), Tab + mouse 160 px up: `tilt (mouse) let go at 45.0 degrees`, and the pointer back at (960, 0) afterwards.
- Clip `analysis/harness/t65-clip.mp4` (17 s, Almorica 180°) and `t65-clip-019.mp4` (9 s, bg019_04 180°).

**At 45°, at 90°, 180°, 270° and 45° (`angle.sh`: Reset Camera, Focus Active, set the turn, raise with L2 + stick, then the sequence; sheets `s-alm-{90,180,270,45}.jpg`, rest pictures full size `t65-alm-*-1rest.png`):**
- *Units and map objects on their cells:* every unit, bush and rock stands upright on its cell at each angle, as at 30°.
- *Hand and AT label:* both stay above Denam at each angle. Measured on Almorica 180° (`t65-pg-alm-180-30.png` against `-45.png`): Denam's feet at y ≈ 570 and the AT label at y ≈ 412 in both. The game draws them upright with the sprites, so they keep the same height on screen above the unit, as Denam's sprite does.
- *Camera-relative Input:* D-pad up twice from Denam: the cursor goes one cell up the screen at 45°, and along the same grid direction as at 30° at 90°, 180°, 270°.
- *Cursor following:* up 8 more, right 6: the camera follows each time, the cursor stays on screen; 23 `keep view: cursor following at N degrees, tilted 15.0 more` pushes, no runaway.
- *Long pans:* 2.5 s each way from Denam, ticket 47's measure with the tilt (`panmeasure.py`), units from the terrain; 30° re-measured the same way:

  | Pan | 90° at 30 / 45 | 180° | 270° | 45° |
  |---|---|---|---|---|
  | up | 6.44 / 6.53 | 3.75 / 2.27 | 3.74 / 2.48 | 1.21 / 1.38 |
  | down | 1.59 / 2.04 | 2.22 / 2.86 | 3.48 / 4.49 | 0.01 / 0.00 |
  | left | 0.33 / 1.10 | 1.58 / 2.12 | 0.01 / 0.01 | 0.00 / 0.00 |
  | right | 2.79 / 3.55 | 0.71 / 0.71 | 1.89 / 2.39 | 0.01 / 0.00 |

  Each pan stops where the game's own rule stops it, as at 30°; the furthest (90° up, 6.53) is as at 30° (6.44); stock 0° up is 5.76. The 45° column at 30° is ticket 64's result exactly (1.21, 0.01, 0.00, 0.01).
- *Bird's-eye View after a pan:* after each pan, the right Bird's-eye View shows the map and the step back returns to the Default View still at 45° (`-5bird1`, `-5back1`, `-5bird2`, `-5back2`).
- *Ground pivot:* log `ground: tilt on a turned view ... pivot from the target to the ground`, then `the game moved a turned camera ... pivot back to the target` on the cursor's moves; F after the second pan gives the Default View over the map at every angle (`-6reset`).

**At 30° nothing changes:** with the tilt at 30 the rotation is the old yaw exactly (no tilt term is built), and the 45° pans at 30 measure the same as ticket 64's to the hundredth.

**bg019_04 at 180°:** at 30° the wall fills the screen and the cursor's box shows through it (`t65-pg-019-180-30.png`); raised to 45° the yard, Denam at the wall's top and the units beyond show (`-45.png`).

**State left:** game stopped (I started both runs; `tor.sh status` said not running before each; no one else's game ran). `make uninstall`, then the game folder's `tor-free-camera.ini` and `tor-free-camera.log` put back as they were (`analysis/ticket65/game-ini-before.ini`, `game-log-before.log`); Almorica's map files restored and hash-checked. Saves hashed before and after: unchanged (`analysis/ticket65/saves-before.sha256`). `mod/edits/` read only. Steam left running.

**Disk nearly full:** `/var/home` was at 100% during this session (as little as 76 KB free at 21:35; about 2 to 8 GB free later, moving as other work wrote and deleted files). The first game start lost its virtual pad when the disk filled (its process could not write, exit 120); I stopped that run (saves unchanged) and started again once there was room. Worth freeing space before more test sessions.

## For the user to look at

- The preview page: https://claude.ai/artifact/QLgbCs1RYeDCzTDJnBSNN6 (the bg019_04 pair first, then the clips).
- In the game, in a Battle on your turn: hold L2 and push the right stick up to raise the camera, down to lower it; let go and it stays. The zoom is now L2 + D-pad up/down. With the keyboard: hold Tab and move the mouse up or down. L3 (with L2) or F puts it back. Try a turned view at 180° behind a wall (bg019_04 or the Almorica castle).
- Settings in `tor-free-camera.ini`: `stick_tilt_speed`, `mouse_tilt_speed`, `invert_stick_tilt`, `invert_mouse_tilt`, `invert_dpad_zoom`.
- Two readings of mine to confirm: up raises the camera; a Preset View step keeps the held tilt.

## Comments

- 2026-12-07, the user: "65 accepted". The agent's two readings stand (dispatcher's Q28, Q29): stick or mouse up raises the camera toward looking down, with invert settings; a Preset View step keeps the held tilt.
