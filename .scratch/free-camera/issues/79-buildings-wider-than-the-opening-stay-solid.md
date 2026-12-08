# 79: Buildings wider than 7 cells stay solid

**What to build:** A decision for the user, then maybe a rule change: a tower or block wider than the Piece rule's 7 × 7 opening counts as ground, so it never fades, and the units behind it only show as Figures.

Found by ticket 74 (offline, all 266 battle maps). On `bg120_05_c0_t00` at 180°, the central tower hides 58% of the play area and nothing fades (picture: `analysis/ticket74/page/5-terrain.jpg`). By ADR 0008 plain terrain never fades (ticket 69's pick H″), so this follows the rule; it is a choice, not a bug.

**Blocked by:** none for the offline check (offline lane)

**Status:** wontfix (2026-12-08): wide buildings stay solid; units behind them show as Figures (Q43, Q47)

## Numbers (ticket 74, a unit on every cell, depth test on)

- Plain terrain keeps 40%+ of the play area hidden at the worst angle on 43 maps (13.1% on average over the angles). Most are the maps' own cliffs seen from behind; some are wide buildings.
- An 11 × 11 opening instead of 7 × 7 (checked on every map, `analysis/ticket74/src/open5.py`): maps with 40%+ hidden 43 → 7; play area hidden after everyone's fade 14.0% → 9.8%. But Pieces grow from 26% to 38% of the play cells, so more raised ground fades (ticket 74's faults 3 and 4); Pieces 2,130 → 1,657 (merged), ground-test Pieces 767 → 500.

## Acceptance

- [ ] The user decides: leave it (Figures only), or previews of a wider opening or another test for wide buildings, with ticket 74's numbers on every map.

## Comments

- 2026-12-08, the user: "yes to Q41, Q42 and Q43". Q41: side caps and the 10-degree hold, both ported in ticket 76 after 73. Q42: ticket 77 explored now, offline samples for the user to pick from, one aspect at a time. Q43: ticket 79 left for now (hidden units already show as Figures); looked at again in the game after 73.

- 2026-12-08, dispatcher: the user said yes to Q45 (walls and houses fade whenever they hide walkable ground). Ticket 81 measures this ticket's 11 × 11 opening as a variant of that rule.

- 2026-12-08, the user (Q47): "new rule without wide buildings". Ticket 81 measured the 11 × 11 opening: 4 points less hidden, but 51 more maps more than half see-through and 21 more with holes. Closed.
