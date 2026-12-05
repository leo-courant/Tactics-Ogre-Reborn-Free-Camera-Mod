# 22: Left-stick pan at a turned view runs the camera off the map

**What to build:** Panning with the left stick at any Yaw Offset keeps the camera over the map, as it does in the Default View, and never leaves the battle camera in a state Reset Camera can't fix.

Found in ticket 21 (2026-11-28) at Almorica, during Denam's turn.

**Blocked by:** none

**Status:** done (2026-11-29), accepted by the user (2026-11-29). First on branch `ticket-22-pan-runaway`, never merged; carried onto the current work (after ticket 32) on `ticket-22-left-stick-pan` on 2026-12-05, not committed yet

## What happened

1. Yaw Offset 180° by keyboard (T twice), out of the Move menu with B, then the left stick held right for 0.9 s.
2. The map left the screen (`analysis/harness/t21-180b.png`); holding left for 0.7 s didn't bring it back (`t21-180c.png`).
3. `tools/memscan/turn.py show` then read the target at y ≈ 3.0·10⁷ (x and z normal).
4. Moving the cursor started a chase (mode 3) toward x, z ≈ −9·10⁶.
5. F (Reset Camera) set the Yaw Offset to 0 but didn't fix the target.
6. Writing a sane target and eye into the camera object (`analysis/camfix.py`) recovered it, and the Battle went on normally.

## Guesses

- The pan may clamp the target to the map in the stock screen axes. With the mod's camera-relative input (ticket 09) the stick turns with the view, and the clamp may then push the wrong way.
- Or the y blow-up is a height lookup off the map's grid.
- Not yet checked whether the same pan at 0° is clamped, or whether 90° and 270° do it too.

## Acceptance (draft)

- [x] At 0°, 90°, 180° and 270°, holding the left stick in each direction stops at the map's edge as at 0° stock. It stops where the game's own clamp stops it: the middle of the screen stays over the map's box on screen, as at 0°. At 0° stock, holding up or right also ends on mostly empty sky, and turned views do the same in the directions where the box is empty.
- [x] The camera target stays finite. Reset Camera brings back the Default View, but not always on the cursor: after a screen-up pan at 180° the target is up in the air, and the Default View then shows sky until you pan back (one second of stick). That's ticket 37.

## Reproduced (2026-11-28, ticket 21's second session)

- **At 270°**, 0.3 s pushes right moved the target 2.34 cells each, along the screen. The first push jumped, because `analysis/camfix.py` had just written the target and the game re-synced it.
- **At 180°**, the very first 0.3 s push right sent the target to (−7.3·10⁶, 19, 7.3·10⁶). The next went to about −1.9·10¹² and the third to −1.2·10¹⁴, where it stays. The x and z blow up with opposite signs.
- **Who writes the target:** a copy helper (`0x43e20`) called from `0x2921bf`, in the camera's per-frame update (`0x2914a0`, from `0x292b7d`), run by the frame camera function (`0x28b744`). Captures: `analysis/t22-watch.txt`.
  - The stack holds the stock camera's axes (±0.707, 0.866): the game camera object is never turned (the mod hands View build a turned copy, ADR 0002).
- **Guess:** only exactly 180° blows up, which fits code that builds the rotation between two directions with a 1 / (1 + cos θ) term. That is zero when the stock direction and the turned one are opposite.
  - The pan or keep-in-view code may compare the game camera's own (stock) forward with the view View build returns (turned).
  - If so, a cheap fix is to never hand that code an exact 180°.
  - Next step: confirm with a turn of 179° (Free Turn), then find the division in `0x2914a0`'s callees.

## Result (2026-11-29)

**The guess was wrong.** There is no 1 / (1 + cos θ) term. The pan is a one-frame camera move (mode 4) whose shift is cut by a clamp, and the two disagree once the view is turned:

- The clamp (`0x2925f0`) measures the map's box on screen through the turned view and cuts the shift so the middle of the screen stays over it.
- Mode 4 then moves the eye along the game camera's stock right and up, which the mod never turns.
- At 180° the pan moves the map the opposite way on screen. The box also comes out inside out, because it is built from four fixed corners that are the outermost only in the stock views. So each frame's correction pushes further out.

Details are in [docs/camera-code.md](../../../docs/camera-code.md#the-left-sticks-pan).

**Fix** (`mod/src/keep_view.c`, three hooks that each go through untouched with no turn):

1. The map's box on screen (`0x28a740`): when the view is turned, it is the box around all eight corners. Each corner is projected by the game's own function. In the stock views that is the same box.
2. The camera update (`0x2914a0`): in mode 4 with a turned view, it hands the move the shift along the stock axes that gives the clamp's shift on the turned screen, then puts the game's values back.
   - The game keeps its target on a plane square to the stock forward, so the shift is solved inside that plane, by damped least squares.
   - It is exact where the plane faces the view and limited to 5 times the game's shift where it doesn't (near 110° and 250°).
   - Checked at every degree on the host (`kv_test.c`): no angle in either view lets a correction feed itself.
3. Keep a point on screen (`0x3a3640`) has the same flaw. Its call to eye from point is redirected through the same solve. It never ran in this ticket's tests, so this part is untested in the game.

**Tested in the game** (Almorica, Denam's turn, keyboard Quarter Turns, left stick held 0.9 s each way; target read with `turn.py`):

| View | Right | Left | Up | Down |
|---|---|---|---|---|
| 0° (stock, for comparison) | stops at the edge | stops | mostly sky at the limit | stops |
| 180° before | ran off to 10¹⁴ | stuck | stuck | stuck |
| 180° after | to the castle edge, (−8.4, 0, +8.4) | back to the start exactly | up 23 along the stock up (target lifted 20) | back to the start exactly |
| 270° after | stops at the edge | back | sky at the limit, as at 0° | back |
| 90° after | to the castle top | back exactly | castle corner and sky | back |
| left Bird's-eye at 90° | pulled back onto the map | back | stops | back |

- With the fix, no run needed `analysis/camfix.py` to recover. It was used only to put the camera at the same start for the before and after clips. Saves were unchanged (hashed before and after).
- Clips: `analysis/harness/t22-before-180.mp4`, `t22-after-180.mp4`, `t22-after-180-all.mp4`.
- Found on the way: from 0°, T (Quarter Turn right) goes to 270° and R to 90°.

**Left for ticket 37:** the turned view turns about the game's target, which the game keeps up in the air on its plane. A screen-up pan on a turned view lifts the target off the ground, and Reset Camera then lands on sky.

## Re-checked on the current build (2026-12-05)

The fix was carried onto the work after ticket 32 unchanged; it applied with no conflicts. The ticket that held the leftover was renumbered from 31 to 37, because 31 had since been used for the hip-roof wall.

- The host check (`analysis/t22/kv_test.c`) still finds no angle where a correction feeds itself.
- In the game (Almorica, Denam's turn, left stick held 0.9 s each way):
  - At 180°: right goes to the castle edge, target (11.1, 1.6, 16.9); left and down come back to the start exactly; up lifts the target by 20 (ticket 37). The same as on 2026-11-29.
  - At 270°: right stops at the map's edge; the target stays finite.
  - Reset Camera brings back the Default View over the map, not centred on the cursor (ticket 37).
- Screenshots `analysis/harness/t22r-*.png`, mod log `t22r-mod.log`. Saves unchanged (hashed before and after); the game folder was left stock.
