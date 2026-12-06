# 45: The "AT" hand marker stands off its place at 90° and 270°

**What to build:** The game's blue hand with its "AT" label stands over the same thing at every Quarter Angle.

Found by the agent on ticket 44 (2026-12-06), in passing.

**Blocked by:** none

**Status:** in progress (2026-12-06)

## What happens

- Golyat's Battle (a New Game, `docs/testing.md`, "To Golyat's Battle"), Denam's turn. At 0° and 180° the hand is drawn over its spot. At 90° and 270° it is about a cell to the side: at 270° it hangs in the air beside the crate with nothing under it.
- Pictures: `analysis/harness/t44-cz-z-090.png`, `t44-cz-z-270.png` (and the 0° and 180° ones beside them).
- Crates and units stay on their cells at every angle, so it is the marker's own placement.
- Not known: what the marker is anchored to (the acting unit, its cell, a height above it), whether Almorica shows the same, and whether other floating markers (damage numbers, status icons, the cursor's height label) share it. Ticket 15 placed the unit sprites for a turned view; this marker may be drawn by another path that ticket didn't cover.

## Acceptance (draft)

- [ ] At 0°, 90°, 180° and 270° the hand and "AT" label stand over the acting unit as in the stock view
- [ ] Other markers drawn the same way are checked and listed
- [ ] Nothing changes at Yaw Offset 0
