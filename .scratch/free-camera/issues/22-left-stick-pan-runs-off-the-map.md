# 22: Left-stick pan at a turned view runs the camera off the map

**What to build:** Panning with the left stick at any Yaw Offset keeps the camera over the map, as it does in the Default View, and never leaves the battle camera in a state Reset Camera can't fix.

Found in ticket 21 (2026-11-28) at Almorica, during Denam's turn.

**Blocked by:** none

**Status:** needs-triage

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

- [ ] At 0°, 90°, 180° and 270°, holding the left stick in each direction stops at the map's edge as at 0° stock
- [ ] The camera target stays finite; Reset Camera always brings back the Default View on the cursor

## Reproduced (2026-11-28, ticket 21's second session)

- **At 270°**, 0.3 s pushes right moved the target 2.34 cells each, along the screen. The first push jumped, because `analysis/camfix.py` had just written the target and the game re-synced it.
- **At 180°**, the very first 0.3 s push right sent the target to (−7.3·10⁶, 19, 7.3·10⁶). The next went to about −1.9·10¹² and the third to −1.2·10¹⁴, where it stays. The x and z blow up with opposite signs.
- **Who writes the target:** a copy helper (`0x43e20`) called from `0x2921bf`, in the camera's per-frame update (`0x2914a0`, from `0x292b7d`), run by the frame camera function (`0x28b744`). Captures: `analysis/t22-watch.txt`.
  - The stack holds the stock camera's axes (±0.707, 0.866): the game camera object is never turned (the mod hands View build a turned copy, ADR 0002).
- **Guess:** only exactly 180° blows up, which fits code that builds the rotation between two directions with a 1 / (1 + cos θ) term. That is zero when the stock direction and the turned one are opposite.
  - The pan or keep-in-view code may compare the game camera's own (stock) forward with the view View build returns (turned).
  - If so, a cheap fix is to never hand that code an exact 180°.
  - Next step: confirm with a turn of 179° (Free Turn), then find the division in `0x2914a0`'s callees.
