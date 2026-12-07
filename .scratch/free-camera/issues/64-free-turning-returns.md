# 64: Free turning returns, as in Triangle Strategy

**What to build:** In Camera Mode the player turns the camera freely and it stays where they let go, at any angle. A quick flick of the stick still makes a Quarter Turn. This follows Triangle Strategy's battle camera ([ADR 0007](../../../docs/adr/0007-free-turning-as-in-triangle-strategy.md), which supersedes ADR 0005).

Decided by the user, 2026-12-07, in ticket 57's interview (Q1, Q5, Q6, Q7, Q14, Q15): "do exactly what triangle strategy does", with the closest equivalent Tactics Ogre allows and no over-engineering.

**Blocked by:** none. Game lane: this changes `mod/src/` and runs the game.

**Status:** done (2026-12-07), accepted by the user

## Controls

- **Controller, Camera Mode:**
  - Holding the right stick left/right turns the camera smoothly, and it stays exactly where it is let go (no settle).
  - A quick flick is one Quarter Turn, as today, and flicks chain.
  - A setting turns the flick off (on by default); then every push turns freely.
- **Keyboard and mouse:** hold Tab and move the mouse left/right to turn. R and T stay Quarter Turns.
- **Reset Camera** (L3 / F) puts the turn back to 0°, as today.
- **Settings** in `tor-free-camera.ini`: stick turn speed, mouse turn speed, invert mouse turn, and the flick switch. `settle_degrees` does not come back.

## Where to start

- Ticket 38 removed the Free Turn in `fa8a200` (follow-up `09e17ce`): `git show fa8a200 -- mod/src` shows what went. Everything downstream still handles any angle.
- `analysis/camera-grill/facts.md` section 3 lists what still works at in-between angles, and what was built later and never checked at rest at one.
- Units and map objects already show their nearest facing, switching 5° past halfway (ADR 0004). Camera-relative Input already rounds to the nearest quarter (`cursor.c`); give it the same 5° margin so it doesn't flicker at exactly 45°. A Bird's-eye View already turns by the nearest Quarter Angle.

## Acceptance

- [x] The view rests at any angle until the player changes it or resets it. Flicks make Quarter Turns and chain, and the flick switch works.
- [x] Tab + mouse turns freely; R and T, the wheel and F work as before.
- [x] Checked at rest at the diagonals (45°, 135°, 225°, 315°) and at one odd angle (20°), on Almorica and Golyat, as below. Every item holds except one: **a long pan up at 135° and 315° on Almorica ends further from the map than stock** (9.15 and 8.92 units against stock's 5.76), written as ticket 68, not fixed here.
  - units and map objects stand on their cells;
  - the cursor hand and the AT label sit on their unit (ticket 45);
  - cursor following doesn't run off (ticket 41);
  - a long pan stays on the map (ticket 47): yes except up at 135° and 315° on Almorica (ticket 68);
  - the Bird's-eye View after a pan lands on the map (ticket 43);
  - the ground pivot holds (ticket 37);
  - Camera-relative Input moves the cursor up the screen.
- [x] Story rooms (ticket 40) and the floating maps' bases (34, 48, 50) were looked at, at one diagonal each.
- [x] `GLOSSARY.md` (Quarter Angle, Quarter Turn, and a Free Turn entry), `docs/mod.md` and `mod/dist/README.txt` describe the controls.
- [x] A plain preview page of in-game captures, saying at the top what is tested: https://claude.ai/artifact/RvQeWLU1dZCL895vF6iaeu
- [x] `mod/edits/` is not touched.

## Built (2026-12-07)

- `mod/src/camera_mode.c`: the stick's Free Turn is back, as before ticket 38 less the settle. A push past 0.5 starts it at once (`stick_turn_speed` × u² degrees a second, u the lean past 0.25); letting the stick back inside 0.3 leaves the view where it is and logs `camera mode: Free Turn (stick) let go at N degrees`. With `flick_quarter_turn` on (default), a push let go within 0.2 s is a Quarter Turn from where the view was heading when the push began, to the next Quarter Angle that way, so flicks chain; a flick during an eased turn doesn't free-turn it. Off, every push is a Free Turn. Leaving Camera Mode mid-push ends the turn the same way.
- `mod/src/kbm.c`: Tab held + mouse left/right is a Free Turn (`mouse_turn_speed` degrees a pixel, `invert_mouse_turn`); the pointer is still put back each frame. Its resting line is logged once the mouse has been still 0.25 s (no settle).
- `mod/src/yaw.c`/`.h`: `yaw_turn_by` and `yaw_animating` back.
- `mod/src/settings.c`/`.h`, `mod/tor-free-camera.ini` (CRLF kept): `stick_turn_speed` (120), `mouse_turn_speed` (0.25), `invert_mouse_turn` (false) back, `flick_quarter_turn` (true) new; `settle_degrees` still read and skipped without a word. The game folder's old file (from ticket 38, without these) read with 0 problems and the defaults.
- `mod/src/cursor.c`: Camera-relative Input keeps the stock tie's choice 5° past the tie. In the Default View the ties are the Quarter Angles themselves (the grid runs diagonally there; at 45°, 135°, 225°, 315° a grid direction points straight up the screen), so the margin lies around the Quarter Angles, not 45°: a view left a degree or two off a Quarter Angle moves the cursor as that Quarter Angle does, and every Quarter Angle still behaves exactly as before (offline table: only 0°–5° with Style A and 355°–360° with Style B change).
- `tools/memscan/yaw.py` (new, analysis only): reads or sets the Yaw Offset in the running game through the `TORFC-YAW-OFFST` marker.
- Docs: `GLOSSARY.md` (Quarter Angle, Quarter Turn, Free Turn), `docs/mod.md` (Camera Mode, settings, log lines, `yaw.py`), `mod/dist/README.txt` (controls, settings, a known limit on the four facings), ADR 0004's consequence line.
- Not decided by the ticket, my reading: a flick from an in-between angle goes to the next Quarter Angle that way (less than 90°), as before ticket 38 and as R / T do; Triangle Strategy's own flick is documented only as "90 degrees".

## Tested in the game (2026-12-07, 20:26 to 21:00)

Build `0.1.0-t64` from this commit's source (the same bytes rebuilt from the committed files; copy `analysis/ticket64/dinput8-tested.dll`), with the user's `mod/edits/` exported as `make install` does. Muted. Three runs: Almorica from save 001; Golyat from a New Game never saved; bg111_10 swapped in for Almorica's map files, from save 001. Exact angles were set with `tools/memscan/yaw.py` with the camera at rest (the same as a Free Turn stopping there). Pictures in `analysis/harness/t64-*.png`, sheets in `analysis/ticket64/s-*.jpg`, logs `analysis/ticket64/mod-*.log`, scripts `analysis/ticket64/angle.sh`, `pan.sh`, `panmeasure.py`.

**Controls (Almorica, log lines from `mod-almorica.log`):**
- Stick held right 0.5 s: `Free Turn (stick) let go at 301.3 degrees`, then `yaw offset: 301 degrees` and no further change (`t64-a-free1.png`).
- A flick (0.1 s) from 301°: `Quarter Turn to 270 degrees (stick flick)`. Two flicks 0.16 s apart: `Quarter Turn to 180`, `Quarter Turn to 90`, one rest at 90, no stop at 180.
- `flick_quarter_turn = false` written into the game's file while running: read with 0 problems; three 0.1 s pushes then gave Free Turns of 10° each (80°, 90°, 100°), no Quarter Turn.
- Tab + mouse 8 × 10 px right: the view turned 20° (100° to 80°), `Free Turn (mouse) let go at 80.0 degrees`, the pointer still at 960, 540.
- R, R, T from 80°: 90°, 180°, 90°. Wheel down and up with Tab: `zoom down (wheel)`, `zoom up (wheel)`. F: back to 0°. L3 from 142°: `Reset Camera (controller)`, 0°.
- Clip `analysis/harness/t64-clip.mp4` (16 s): stick held 1.5 s (Free Turn to 182°), a flick (270°), two flicks (0°, 90°), the stick at 60 % for 2 s (slower, to 142°), L3.

**At each angle (`angle.sh`: Reset Camera, Focus Active, set the angle, then the sequence below; sheets `s-alm-*.jpg`, `s-gol-*.jpg`):**
- *Units and map objects on their cells:* full-size rest pictures `t64-{alm,gol}-{45,135,225,315,20}-1rest.png`. Every unit and map object (Almorica's rocks and bushes, Golyat's crates and bushes) stands upright on its cell, showing one of its four facings, as in ticket 15's 45° capture (`analysis/camera-grill/pics/frame-t15a-045.jpg`), which looks the same.
- *Hand and AT label:* the AT label stands over Denam's head at every angle; the hand stands over the cursor's cell (it moves with the cursor, as at 0°). At 225° on Almorica Denam is behind the castle wall and both show above the wall, where he stands.
- *Camera-relative Input:* D-pad up twice from Denam (crops `analysis/ticket64/c-alm-45-up.jpg`, `c-alm-up.jpg`). The first press after Focus Active only clears the movement range; the second moves the cursor one cell straight up the screen at 45°, 135°, 225°, 315°; at 20° to the cell up and a little left, the grid direction nearest up (25° off).
- *Cursor following:* up 8 more, then right 6: the camera follows each time and the cursor stays on screen near the margin (`-3follow-up`, `-3follow-right`); the log shows `keep view: cursor following at N degrees` pushes, no runaway.
- *Long pans:* 2.5 s up, then a second direction, from Denam. Almorica measured with ticket 47's measure (`panmeasure.py`, reading the camera from the game; `analysis/ticket64/pans.txt`); line of sight from terrain, stock 0° re-measured here: up 5.76 (as ticket 47).

  | Pan | 45° | 135° | 225° | 315° | 20° |
  |---|---|---|---|---|---|
  | up | 1.21 | **9.15** | 0.57 | **8.92** | 0.65 |
  | down | 0.01 | 0.00 | 0.50 | 0.01 | 1.41 |
  | left | 0.00 | 0.00 | 0.00 | 0.01 | 3.84 |
  | right | 0.01 | 0.00 | 0.00 | 0.00 | 0.01 |

  At 135° and 315° the up pan ends with only backdrop on screen (`t64-p-up-135.png`, `t64-p-up-315.png`; also 120° and 150°, `t64-p-up-120.png`, `-150.png`). Cause as far as I can read it: the stock rule keeps the middle inside the rectangle around the map on screen, whose top is the castle top; at these angles the castle stands at one side, so the middle runs on past the far edge. Ticket 68. Golyat (no height table for the measure) by eye against its stock 0° pans (`s-gol-pan0.jpg`: stock 0° left ends with no map on screen, stock down with a sliver): no diagonal pan ends further off than those; the furthest, 225° down, looks like stock 0° down.
- *Bird's-eye View after a pan:* after each pan, the right Bird's-eye View shows the map and the step back returns to the turned view (`-5bird1`, `-5back1`, `-5bird2`, `-5back2`), on both maps at every angle, including after the 135° and 315° up pans.
- *Ground pivot:* the log shows `ground: pan on a turned view (N degrees): pivot from the target to the ground` on each pan; F after the second pan gives the Default View over the map at every angle (`-6reset`), ticket 37's test; at rest the view turned from 0° keeps Denam in the middle of the screen (`-1rest`).

**Story room:** Golyat's ruined house (`bg206_01`, log: `a story room (story-rooms.txt): drawn as the game draws it`), the Yaw Offset set to 45° during the scene: the same picture as at 0° (`t64-g-room-000.png`, `-045.png`; story scenes use an unturned camera). That 45° carried into the Battle because it was set after the Battle start's Reset Camera; a player can't turn during a scene.

**Floating map:** bg111_10 swapped in for Almorica (both map files backed up, restored, hashes match `analysis/ticket64/bg-before.sha256`); log `a floating map (ticket 34): base built ...` and `bg111_10_c0_t00.txt: 1 painted tiles and 40 cuts of the base applied (ticket 48)`, as ticket 53. At 135° and 315°, then panned down to the base (`t64-f-135.png`, `-135-base`, `-315`, `-315-base`): the base is closed, flat-bottomed at 135°, stepped at 315°; no hole or open side seen.

**State left:** game stopped (I started each run; no one else's game was running at any check), `dinput8.dll` and `tor-free-camera-edits/` removed from the game folder, its `tor-free-camera.ini` put back as it was (`analysis/ticket64/game-ini-before.ini`), Almorica's map files restored. Saves hashed before and after: unchanged (`analysis/ticket64/saves-before.sha256`). `mod/edits/` read only (`git status` clean there). Steam left running. `build/dinput8.dll` rebuilt from this commit.

## For the user to look at

- The preview page above: the clip first, then each angle.
- In the game: hold L2 and hold the right stick left or right; let go anywhere. Flick it for a Quarter Turn. With the keyboard, hold Tab and move the mouse. To turn the flick off, set `flick_quarter_turn = false` in `tor-free-camera.ini`.
- Ticket 68 (the up pan at 135° and 315°) needs a decision.

## Comments

- 2026-12-07, the user: "64 accepted". On the flick from an in-between angle (Q19), the user said yes to the dispatcher's recommendation: a flick lands on the next Quarter Angle that way, as R and T do (as built).
