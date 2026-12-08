# 77: A whole Piece fades, its far side too

**What to build:** A way for a large Piece that wraps round part of the map (a rampart ring round a courtyard, the walls of a room) to fade only where it is in the way, instead of whole. Pictures first: the user picks.

Found by ticket 74 (offline, all 266 battle maps). A Piece is every raised cell that side-touches another (ticket 69's rule), so a ring of ramparts is one Piece. When its near side hides the cursor, its far side fades too: it hides nothing and shows the backdrop behind it. On `bg020_11_c2_t00` at 180°, the cursor at the near corner fades the whole ring (154 cells, 48% of the map). Picture: `analysis/ticket74/page/3-whole.jpg`.

**Blocked by:** none for the offline previews (offline lane).

**Status:** needs-info (2026-12-08): from ticket 74; the user says whether to explore it now

## Numbers (ticket 74)

- The share of the map that fades while lying behind the cursor (farther from the eye, so it can't hide it), mean over cursor cells: 1.1% on average over all maps; 5% or more at the worst angle on 44 maps. Worst: `bg020_11_c2_t00` 13.4, `bg170_03_c0_t00` 12.7, `bg014_0C_c2_t00` 12.4, `bg020_0B_c3_t00` 11.8, `bg019_11_c1_t00` 10.5.
- On 34 maps the cursor alone fades 20%+ of the map on average (worst angle).
- Big Pieces by themselves are mostly right: 152 maps have one holding 10%+ of the map (castle walls).

## Candidates to show (nothing per map)

- Split a Piece into runs of wall: its cells grouped by the side of the Piece they face out to, or cut at corners where the run turns; each run fades on its own.
- Fade only the runs that hide something, the rest of the Piece staying solid; the caps close each run.
- Keep in mind the user's rejection in ticket 69 (option H): cuts across a wall or cliff that leave slots.

## Acceptance

- [ ] Offline previews on `bg020_11_c2_t00`, `bg170_03_c0_t00`, `bg185_05_c0_t00` and ticket 69's six scenes, at most 8 pictures, the rest as numbers over all 266 maps (ticket 74's measure).
- [ ] The user picks; the port is a later step.

## Comments
