# 63: Rounded towers get square backs when turned

**What to build:** Undecided. Seen turned, a rounded tower's new back sides would follow its curve, as its front does at 0°.

Found on 2026-12-07 by ticket 58's offline pictures (an agent's finding; the user has not looked yet). On the `bg014` castle maps (17 of them) and `bg105_03` to `_05`, the game's sides at 0° are rounded. The mod's turned sides are flat and square-cornered. Example: `analysis/ticket58/bg014_0B_c2_t00-0-vs-turned.jpg`.

**Blocked by:** none

**Status:** needs-triage (2026-12-07): the user says whether it matters, after seeing the pictures

## Notes

- The rounded faces are not on the grid's lines. The generator builds −x/−z sides on the grid, so a tower's back is a square corner.
- ADR 0003 already names maps with walls off the grid's axes (`bg006_01`) as needing their own rule.
- 37 maps have some game sides off the grid that ticket 58's profile could not measure: `analysis/ticket58/table.tsv`.

## Comments
