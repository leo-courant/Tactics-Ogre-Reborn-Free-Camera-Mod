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
