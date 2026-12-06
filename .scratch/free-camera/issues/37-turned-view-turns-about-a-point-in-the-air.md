# 37: A turned view turns about a point in the air

**What to build:** A turned view turns about a point on the map, so that panning on a turned view keeps the camera's target on the ground, and Reset Camera always lands over the map.

Found in ticket 22 (2026-11-29).

**Blocked by:** 22

**Status:** ready-for-agent (2026-12-06: the user chose option 1 of "Left to do"; build and test it)

## What happens

- The game keeps its eye on a plane 50 units from the world origin along the stock forward, so its target is always on a plane square to the stock forward (docs/camera-code.md, "The left stick's pan"). Its own pans and chases slide the target along that plane.
  - In the stock view that's invisible: moving the target along the stock view ray changes nothing on screen.
- The mod turns the view about the game's target (ADR 0002). Once the target has slid off the ground, the turned view turns about a point in the air.
- A screen-up pan on a turned view has to move the target across that plane. That lifts the target off the ground: by twice the shift at 180°, and more toward 110° and 250°, where the turned view sees the plane edge-on.
- Seen in the game at 180°: holding up for 0.9 s lifted the target 20 units. Reset Camera then showed only sky in the Default View, until a pan brought the map back (about 1 s of stick). Screenshot: `analysis/harness/t22-fix2-after-reset.png`.
- A view step into a Bird's-eye View from a lifted target also starts on sky (`analysis/harness/t22-fix2-bird-start.png`).
- Cursor chases (mode 3) leave the target slightly off the cursor along the stock ray too, so even without panning a turned view may not turn exactly about the cursor. Not measured.

## Idea

Turn the view about the point where the stock view ray through the target meets the ground, not about the target itself.

- At rest on the cursor that's the same point, so nothing changes there.
- A pan would then move that ground point by exactly the shift on the turned screen. The ground is seen at the same slant from every Yaw Offset, so it never goes edge-on, and the target can't float.
- This changes ADR 0002's "turned about the look-at target", so it needs a decision.
- Open: which height is "the ground". The cursor's height? A height taken when the game places the camera? A ray cast into the map, which would jump at cliffs?

## Acceptance (draft)

- [ ] Pan up, down, left and right at 90°, 180° and 270°, then Reset Camera: the Default View is over the map
- [ ] At rest on the cursor nothing changes from today
- [ ] Nothing changes at Yaw Offset 0

## Decided (user, 2026-12-05)

Turn about the map's height under the middle of the screen, kept while the left stick pans. Rejected: one fixed height per map (at rest on high or low ground the turn would swing about a point a couple of cells off the unit), and keeping the target as the pivot and only making Reset Camera go back to the cursor (turning after a pan would still swing about a point in the air).

## Found first (2026-12-05, traced in the game)

- The game's target isn't tied to the cursor. Cursor steps that stay on screen don't move the camera at all, and LB moves it only far enough to bring the unit on screen: the target after LB was (9.79, 2.52, 9.96), on no cell's line of sight.
- So there is no ground point to borrow from the game. "Eye from view" (`0x290e20`, 13 callers) is called by the cursor move with eye-like points, not ground points. Trace: `analysis/t37/aim-*.txt`, script `analysis/t37/trace-aim.sh`.

## Built (2026-12-05)

- `mod/src/ground.c`: the pivot is where the stock line of sight through the target meets a height h. h is the map's: the face of the map mesh that line meets nearest the target (`hidden_sides_ray_nearest`).
  - Taken afresh whenever the target moves with no turn (nothing shows then).
  - Kept while the left stick pans a turned view.
  - Eased (0.15 s) while the game moves a turned camera itself: the cursor leaving the screen, the next unit, AI turns.
  - Left alone while the camera rests, so turning never shifts it.
  - Only in a Battle (battle camera active), and reset between Battles. Only the battle camera; the action camera turns about its target as before.
- `yaw.c` turns the battle camera's eye and target about the pivot's vertical axis. With no turn nothing changes (the call still goes through untouched).
- `keep_view.c`: the pan's correction is now exact. A push moves the pivot across the ground, which the turned view sees at the same slant from every side. Host check (`analysis/t37/ground_test.c`), every degree: error 0, gain 1 in both views, largest push 2 times the game's (at 180°). The damped solve, kept for when there is no map, had a weakest gain of 0.33 and pushes up to 4.3 times.

## To test in the game

- Pan up, down, left and right at 90°, 180° and 270°, then Reset Camera: the Default View is over the map (before: sky after an up-pan at 180°, `analysis/harness/t22-fix2-after-reset.png`).
- At rest on Denam, turning keeps him in the middle of the screen.
- A turn after a pan stays on the map.
- The log's `ground:` line shows the height taken at the Battle's start.
- Moving the cursor past the screen's edge on a turned view (90°, 180°, 270°; at rest and after a pan) keeps the camera on the map (added 2026-12-06).
- Stepping into a Bird's-eye View and back on a turned view doesn't crash (added 2026-12-06).

## Left to do

- **Decision needed (the user): moving the cursor off the screen on a turned view runs the camera off the map** (seen at 180°; 90° and 270° not tried) (third session below). It comes from turning about the ground point at all, so it can't be fixed without touching what was decided on 2026-12-05. Options seen so far, none tested:
  1. Turn about the ground point only after a left-stick pan, until the game next moves the camera itself (cursor off screen, next unit, AI turn); from then on about the target, as before this ticket. Pan, then Reset Camera, and a turn after a pan, keep working; a game move after a pan would shift the turned view once (eased or at once) as the pivot goes back to the target.
  2. Keep the ground point through the game's moves and correct the game's cursor following for it, as ticket 22 did for the pan. That first needs the code that moves the camera after a cursor step found and understood: not the keep-point call ticket 22 hooks (it never ran), and the result of the search `0x398e60` alone doesn't explain targets 300 units under the map. Unknown size.
- Once decided: build, then rerun every check under "To test in the game" plus the D-pad one (at 90°, 180° and 270°, at rest and after a pan: five presses past the screen's edge), and the Bird's-eye step and back (the crash).
- State left (2026-12-06, 12:15): the game is stopped, the game folder holds no `dinput8.dll` (`tor-free-camera.ini` and `.log` are still there), saves unchanged (hashed before and after). `build/dinput8.dll` is the committed build (with the crash fix). Steam was left running.
- Earlier attempts, kept for the record: a session on 2026-12-06 never started (Steam was closed and agents weren't then allowed to start it); a second was cut off by a usage limit while skipping the pre-battle scene.

## Tested in the game (2026-12-06, Almorica, Denam's turn, save 001)

Written as each check ran. Pictures are in `analysis/harness/` (not in git).

### First session: the build of 2026-12-05 (4ec1e7e)

- **The log's `ground:` line: there.** `ground: turned views turn about the map at height 12.25 under the target (0.50, 12.25, 0.50)`, in the same millisecond as `battle camera activated (Battle start)`.
- **At rest on Denam, turning: fails.** Denam swings about the middle of the screen: his cell's frame is 17 px under the middle at 0°, 30 px right of it at 270°, 16 px above it at 180° and 30 px left of it at 90° (960 px wide pictures: `t37-rest-0.png`, `t37-rest-90.png` (270°), `t37-rest-180.png`, `t37-rest-270.png` (90°), together in `t37-rest-montage.png`). Before this ticket the frame stayed 17 px under the middle at 180° (`t22r-180-start.png`).
  - Why: the game doesn't look at the top of the cell. Its target on Denam is (19.5, 1.633, 8.5), 4 steps high, and the map's top there is 3 steps (1.225, read from `bg003_01_c0_t00.dat`). So the line of sight meets the ground 0.7 cells behind the cell's middle, at its far corner, and the view turned about that corner.
  - The ticket's "at rest on the cursor that's the same point" was wrong by that one step.
- **Pan up at 180°, then Reset Camera: the Default View shows the same ground as the turned view did.** The target no longer lifts: after 0.3 s of up it is at (20.9, -1.8, 9.9), under the ground, and both views are centred on the ground about (24, 13), one cell off the map's +x edge (`t37b-180-up03-1turned.png`, `-2panned.png`, `-3reset.png`; the map is on screen in all three).
  - The pan is fast: 0.3 s of stick moves the view 5 cells. After 0.9 s the turned view itself shows no map, and so does the Default View after Reset (`t37a-180-up.png`, `t37a-180-up-reset.png`). The stop is the game's own (ticket 22): 2.5 s goes no further than 0.9 s did, to within 3 cells.

### Fix, then a second session (build of 2026-12-06)

**Fix** (`mod/src/ground.c`): a target within one height step (and 5%) of the map's height on its line of sight counts as on the ground, and the height kept is then the target's own. At rest on a unit the view turns about the target again, as before this ticket; after a pan the target is further from the ground than that and the map's height is used.

- **At rest on Denam, turning: passes.** His cell's frame is at the same place, 17 px under the middle, at 0°, 90°, 180° and 270° (to within 3 px), and back at 0° (`t37c-rest-000.png`, `-090`, `-180`, `-270`, `-360`; the four together in `t37c-rest-sheet.png`).
- **The log's `ground:` line:** the same as in the first session.
- **Pan up, down, left and right at 90°, 180° and 270°, then Reset Camera: the Default View is over the map, all twelve.** Each run starts over the map's middle (the camera written there with `analysis/camfix.py`: cell (11, 8), target one step above its top), turns by keyboard, holds the left stick 0.3 s, then F. The target is read with `turn.py`; "under the middle" is where the Default View's line of sight through it meets the map file's mesh.

  | View | Pan | Target after the pan | Under the middle of the Default View after Reset |
  |---|---|---|---|
  | 90° | up | (8.5, 5.0, 16.75) | cell (6, 15) |
  | 90° | down | (19.75, 5.0, 5.5) | cell (15, 1) |
  | 90° | left | (14.8, 3.3, 11.8) | cell (14, 11) |
  | 90° | right | (13.4, 6.7, 10.4) | cell (10, 7) |
  | 180° | up | (15.5, 1.6, 12.5) | cell (15, 12) |
  | 180° | down | (12.7, 8.4, 9.7) | cell (6, 3) |
  | 180° | left | (16.9, 5.0, 8.3) | cell (12, 4) |
  | 180° | right | (11.3, 5.0, 13.9) | cell (8, 11) |
  | 270° | up | (19.75, 5.0, 5.5) | cell (15, 1) |
  | 270° | down | (8.5, 5.0, 16.75) | cell (6, 15) |
  | 270° | left | (13.4, 6.7, 10.4) | cell (10, 7) |
  | 270° | right | (14.8, 3.3, 11.8) | cell (14, 11) |

  Pictures: `t37d-090-sheet.png`, `t37d-180-sheet.png`, `t37d-270-sheet.png` (per row: turned, panned, after Reset); single shots `t37d-<angle>-<direction>-1turned.png`, `-2panned.png`, `-3reset.png`. The 180° sheet was looked at: all four Default Views show the map.
- **A turn after a pan stays on the map: passes.** From rest on Denam, 0.3 s of up in the Default View lifts the target to (18.1, 5.1, 7.1), 3.4 above the ground at cell (13, 2). Turned to 90°, 180° and 270°, the view stays on that ground: Denam is 170 px under the middle at 0°, 345 px left of it at 90°, 170 px above at 180° and 340 px right at 270° (`t37e-sheet.png`).
- **The game moving a turned camera (RB to the next unit at 180°): the view stays on the map** (`t37f-sheet.png`). The game only brings the unit onto the screen, so the unit isn't in the middle and swings when turned, as at 0°.
- **Not fixed: Reset Camera after a pan from high ground to low.** The height is kept while the left stick pans (as decided), so after a pan the view turns about a point as far above or below the ground as the ground rose or fell on the way. At 180° the Default View after Reset is then centred 3.5 times that height away from what the turned view showed. In the 180° up run above that was 4 cells (kept height 2.86, ground 1.22). A pan from Almorica's castle top (12) down to the field would be about 38 cells, off the map. Not tested in the game.
- **Not fixed: a view step into a Bird's-eye View on a turned view.** At 180°, at rest on Denam, right stick left puts the game's target at (23.5, 1.2, 31.2), 14 cells off the map, and the screen shows no map (`t37h-180-rest-bird.png`). After a 0.3 s up-pan it goes to (26.9, 1.2, 42.5) (`t37g-sheet.png`). At 0° the same step is fine (`t37h-0-up-bird.png`). The game works out the new target itself, on a plane at height 1.22; the lift this ticket removed wasn't the cause.
- **The game crashed** on the step back from the left Bird's-eye View at 90°, at rest on Denam (the camera written with `camfix.py` first). Proton's log: `stack overflow 1920 bytes` on the game's main thread. The step into that view had put the target at (-0.5, 1.2, 6.5), just off the map's castle side (`t37h-090-rest-bird.png`). Not yet known: whether it happens again, and whether builds before this ticket do it.
  - **It happens again, and only since this ticket.** The build of 2026-12-06 crashed the same way every time: the first time above, again a few minutes later (`t37i-090-bird.png` and `t37i-090-back.png` are the same frame), and again after a fresh start (Reset Camera, camera on Denam with `camfix.py`, R, right stick left, right stick right; Proton's log: the same `stack overflow 1920 bytes`). Two diagnostic builds of the same code crashed the same way. The build before this ticket (1aef101, called "pre-37" in its log) didn't crash in 3 tries of the same steps (`t37j-old-090-*.png`, `t37j-old-090b-*`, `t37j-old-090c-*`).
  - **The Bird's-eye targets off the map are older than this ticket.** The pre-37 build puts the target at the same places: (-0.57, 1.2, 6.5) at 90° and (23.4, 1.2, 31.2) at 180°, where the screen shows no map (`t37j-old-180-2bird.png`). That belongs with the view steps of ticket 22, not here.
  - **Why it crashed.** A build that sampled the main thread's stack every millisecond (not committed) caught it 364 KB deep: about 700 frames of `0x398e60` calling itself (return address `0x399371`), each calling View build at `0x399083`. `0x398e60` is the game's keep-cursor-on-screen search. It places the battle camera on one cell after another, measures each through View build (so turned by the mod), and recurses until the cursor is inside the screen. The ground height at the crash was 3.95, the target's own height 1.22: turned about a point that far along the line of sight, the cursor was outside the screen for every cell the search tried. Before this ticket each tried camera turned about its own target, which keeps the cursor in the middle.
  - **Fix** (`mod/src/ground.c`, `ground_pivot`): the kept height is the shown camera's. A camera whose target isn't the one the frame's view last showed is one the game is trying out within the frame, and it turns about its own target, as before this ticket.

### Third session: the crash fix (build of 2026-12-06, 11:52)

- **Step into the left Bird's-eye View and back, at rest on Denam: no crash.** 3 times at 90°, once at 270°, once at 180°. The Bird's-eye targets are now the pre-37 build's to the third decimal ((-0.574, 1.225, 6.512) at 90°). Pictures `t37k-090a-*` … `t37k-090c-*`, `t37k-270-*`, `t37k-180-*` (`-1turned`, `-2bird`, `-3back`).
- **The log's `ground:` line:** the same as before.
- **Pan, then Reset Camera, at 90°, 180°, 270°, all four directions: the Default View is over the map, all twelve,** on the same cells as the table above (90° left now cell (14, 10) instead of (14, 11)). Pictures `t37k-<angle>-<direction>-1turned.png`, `-2panned.png`, `-3reset.png`. Looked at: 180° up (panned view shows the map's edge and the castle; after Reset the bridge and Denam) and 90° down.
- **At rest on Denam, turning: passes.** Denam stays just under the middle at 0°, 90°, 180° and 270° (`t37k-rest-sheet.png`).
- **A turn after a pan stays on the map: passes.** 0.3 s of up at 0° lifts the target to (19.98, 6.62, 8.98); turned to 90°, 180° and 270° the map stays on screen (`t37k-e-sheet.png`).
- **Fails, not fixed: moving the cursor on a turned view runs the camera off the map.** At 180°, at rest on Denam, each D-pad press past the screen's edge moves the camera twice as far as the last, the wrong way: the target went (20.1, 0.3, 9.1), (20.8, -1.6, 9.8), (22.1, -4.8, 11.1), … (695.8, -1655.0, 684.8) in 13 presses; the screen shows only the backdrop (`t37k-m-180-dpad.png`). After a 0.3 s up-pan at 180° the same happens from the first press.
  - Not in the build before this ticket: there the same presses after the same pan bring the camera back toward Denam (target y 8.26, 6.03, 4.89, 4.04, 3.31, 2.95).
  - It is the ground pivot itself, not the crash fix. A test build with switches (not committed) gave in one session: crash fix off, the same runaway (gain about 2 a press); ground pivot off (turned about the target, as before), the camera stays near Denam (`t37m-rest180-dpad-nopivot.png`).
  - Tried, not enough: easing the kept height toward the target's own (in place of the map's) while the game moves the camera. That cured it at rest on Denam (the target moves about 2 units in 10 presses and stops, `t37n-rest180-dpad.png`) but not after a pan (runaway from the first press).
  - Why, as far as known: the game's cursor following decides where to move the camera by measuring through View build, assuming the view moves with the target. With the pivot on the ground below a target that has left the ground, a move of the target moves the turned view by about twice as much and not in the same direction (the ground point slides along the line of sight), so each correction overshoots. The keep-point hook of ticket 22 (`keep view: first push corrected`) never ran, so it isn't that path.

## Comments

- 2026-12-06, the user, after the explainer https://claude.ai/artifact/1XVhUNJu2emYHc1RQUjfNZ : "go with option 1". That is: the view turns about the ground point only after a left-stick pan, and goes back to turning about the target once the game next moves the camera itself (cursor past the screen's edge, next unit, AI turn). The one shift of the picture at that moment is accepted.
