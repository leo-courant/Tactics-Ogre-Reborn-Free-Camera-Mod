# 79: Buildings wider than 7 cells stay solid

**What to build:** A decision for the user, then maybe a rule change: a tower or block wider than the Piece rule's 7 × 7 opening counts as ground, so it never fades, and the units behind it only show as Figures.

Found by ticket 74 (offline, all 266 battle maps). On `bg120_05_c0_t00` at 180°, the central tower hides 58% of the play area and nothing fades (picture: `analysis/ticket74/page/5-terrain.jpg`). By ADR 0008 plain terrain never fades (ticket 69's pick H″), so this follows the rule; it is a choice, not a bug.

**Blocked by:** none for the offline check (offline lane)

**Status:** needs-info (2026-12-08): from ticket 74; the user says whether wide buildings should fade

## Numbers (ticket 74, a unit on every cell, depth test on)

- Plain terrain keeps 40%+ of the play area hidden at the worst angle on 43 maps (13.1% on average over the angles). Most are the maps' own cliffs seen from behind; some are wide buildings.
- An 11 × 11 opening instead of 7 × 7 (checked on every map, `analysis/ticket74/src/open5.py`): maps with 40%+ hidden 43 → 7; play area hidden after everyone's fade 14.0% → 9.8%. But Pieces grow from 26% to 38% of the play cells, so more raised ground fades (ticket 74's faults 3 and 4); Pieces 2,130 → 1,657 (merged), ground-test Pieces 767 → 500.

## Acceptance

- [ ] The user decides: leave it (Figures only), or previews of a wider opening or another test for wide buildings, with ticket 74's numbers on every map.

## Comments
