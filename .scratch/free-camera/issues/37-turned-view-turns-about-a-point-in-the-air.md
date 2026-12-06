# 37: A turned view turns about a point in the air

**What to build:** A turned view turns about a point on the map, so that panning on a turned view keeps the camera's target on the ground, and Reset Camera always lands over the map.

Found in ticket 22 (2026-11-29).

**Blocked by:** 22

**Status:** in progress (built 2026-12-05; a game test session on 2026-12-06 was cut off by a usage limit before any check was recorded)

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

## Left to do

- All four checks above. None has run yet.
- 2026-12-06: a test session was tried and never started. `tor.sh start` stopped at "Steam client is not running", before making the pad or the mute sink. The agent didn't start Steam itself: that opens the user's Steam client on their desktop and signs them in, which the testing rules (docs/testing.md) don't cover. The GPU was fine (`nvidia-smi` saw it).
- State left: `build/dinput8.dll` is the current build of 4ec1e7e (0.1.0). The game folder is stock (the DLL was copied in, then removed). Saves untouched.
- To pick up: with Steam running, copy `build/dinput8.dll` into the game folder and follow docs/testing.md to Denam's turn at Almorica. On the load list, check that 001 is highlighted before confirming: a stray `GAME-00000002.SAV` is in the save folder.

- 2026-12-06 (dispatcher): an agent started Steam and the game, and was cut off by a usage limit while skipping the pre-battle scene. Nothing was recorded or committed. The dispatcher stopped the game and removed `dinput8.dll` from the game folder; `tor-free-camera.ini` and `.log` of that session are still there. Steam was left running. All the checks under "To test in the game" are still to do.
