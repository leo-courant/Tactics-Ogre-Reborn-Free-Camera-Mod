# 77: A whole Piece fades, its far side too

**What to build:** A way for a large Piece that wraps round part of the map (a rampart ring round a courtyard, the walls of a room) to fade only where it is in the way, instead of whole. Pictures first: the user picks.

Found by ticket 74 (offline, all 266 battle maps). A Piece is every raised cell that side-touches another (ticket 69's rule), so a ring of ramparts is one Piece. When its near side hides the cursor, its far side fades too: it hides nothing and shows the backdrop behind it. On `bg020_11_c2_t00` at 180°, the cursor at the near corner fades the whole ring (154 cells, 48% of the map). Picture: `analysis/ticket74/page/3-whole.jpg`.

**Blocked by:** none for the offline previews (offline lane).

**Status:** wontfix (2026-12-08): the user keeps whole Pieces fading (Q44)

## Numbers (ticket 74)

- The share of the map that fades while lying behind the cursor (farther from the eye, so it can't hide it), mean over cursor cells: 1.1% on average over all maps; 5% or more at the worst angle on 44 maps. Worst: `bg020_11_c2_t00` 13.4, `bg170_03_c0_t00` 12.7, `bg014_0C_c2_t00` 12.4, `bg020_0B_c3_t00` 11.8, `bg019_11_c1_t00` 10.5.
- On 34 maps the cursor alone fades 20%+ of the map on average (worst angle).
- Big Pieces by themselves are mostly right: 152 maps have one holding 10%+ of the map (castle walls).

## Candidates to show (nothing per map)

- Split a Piece into runs of wall: its cells grouped by the side of the Piece they face out to, or cut at corners where the run turns; each run fades on its own.
- Fade only the runs that hide something, the rest of the Piece staying solid; the caps close each run.
- Keep in mind the user's rejection in ticket 69 (option H): cuts across a wall or cliff that leave slots.

## Acceptance

- [x] Offline previews on `bg020_11_c2_t00`, `bg170_03_c0_t00`, `bg185_05_c0_t00` and ticket 69's six scenes, at most 8 pictures, the rest as numbers over all 266 maps (ticket 74's measure).
- [ ] The user picks; the port is a later step.

## Findings (offline samples, 2026-12-08)

Work folder `analysis/ticket77/` (gitignored). `src/sweep77.c` includes the shipped `fade.c` (ticket 74's snapshot,
`../ticket74/shipped/`) and runs its hiding test (`mark_hiders`' rays and hit rule) with four ways of limiting what fades;
`src/runs.h` cuts the Pieces; `src/render77.c` is ticket 74's renderer fed a set of fading cells, with the depth test
(73), the top cap and side caps (76) closing every cut: a side cap between a fading cell and a cell of the same Piece
that stays rises to that cell's top. All 266 maps, 45 to 315 every 45 degrees, every play cell as the cursor; flicker
every 5 degrees over a full turn with the 10-degree hold; timings on one core. `src/run77.py`, `src/summarize77.py`
(`table.tsv`, `summary.json`), `src/pics77.py`, `src/page77.py`. Hidden Sides regenerated from ticket 74's recipe
with the user's edits (read only), deleted after the run. Mode "today" reproduces ticket 74 exactly (flicker 21.5 / 3.3,
holes, hidden share).

The candidates, one rule each for every map:

- **A, sides:** a Piece that wraps round ground (its centre isn't on one of its cells: a ring, a U, an L) is cut into
  its four sides, each cell by the side of the centre it lies on; parts under 9 cells join a neighbour.
- **B, straight runs:** a wrapping Piece is cut where the wall turns: a cell whose straight run of the Piece along one
  axis is twice the other (4+ cells) belongs to a run that way; corners join the run they touch most; parts under 9
  cells join a neighbour. Houses, towers and straight walls stay whole in A and B (83 and 76 maps have a Piece cut).
- **C, the near part:** of a Piece that hides, only its cells no more than half a cell farther from the eye than the
  farthest cell it hides fade (along the view, on the ground plan); worked out again each frame.

In A and B a ray through the solid inside of a part that stays marks it too (only on cut Pieces): without it, a run
that stays hid the cursor through its side cap (`bg020_11_c2_t00` 180°). The hidden share now counts what drawn caps
hide (today's numbers a little above ticket 74's).

| all 266 maps, mean over 7 angles | today | A sides | B runs | C near part |
|---|---|---|---|---|
| far side: share of the map fading behind the cursor (%) | 1.13 | 0.45 | 0.54 | 0.00 |
| at the worst angle, mean (%) | 2.08 | 0.90 | 1.19 | 0.00 |
| maps reaching 5% (worst angle) | 48 | 12 | 14 | 0 |
| worst map (%) | 14.4 | 12.4 | 12.4 | 0.0 |
| map fading for the cursor alone (%) | 4.36 | 2.87 | 3.28 | 3.16 |
| play area hidden, a unit on every cell (%) | 15.40 | 15.41 | 15.40 | 15.43 |
| maps where it rises 1+ point at an angle | - | 3 | 2 | 7 (max 1.7) |
| units a Figure with their own fade (%) | 8.75 | 8.76 | 8.75 | 8.75 |
| cursor shows less than today (of 9,800 sampled) | 0 | 33 | 38 | 0 |
| holes, everyone's fade (% of picture) / maps 1%+ | 0.18 / 33 | 0.18 / 33 | 0.18 / 33 | 0.17 / 32 |
| holes, cursor alone (% of picture) / maps 1%+ | 0.11 / 28 | 0.06 / 28 | 0.09 / 28 | 0.08 / 27 |
| flicker, 10° hold: cursor cells with a blink (%) | 3.3 | 2.8 | 2.9 | 3.3 |
| flicker without the hold (%) | 21.5 | 23.1 | 21.7 | 28.0 |
| map changing per cursor step (%) | 1.52 | 1.16 | 1.25 | 1.11 |
| decision, cursor + 24 units, mean (ms) | 0.53 | 0.54 | 0.53 | 0.53 |
| decision, 64 units, slowest (ms) | 15.5 | 15.8 | 15.4 | 17.7 |

"Behind" counts a cell exactly one farther now (today 48 maps, ticket 74 said 44). C is 0 there by its own rule; the
other rows say whether it still uncovers enough. Dropped for the hidden share or holes: none (all within a few
hundredths of a point). A and B have a fault of their own: on 33 and 38 sampled cursor cells the cursor shows less than
today (from half to seven eighths: a run that stays still covers a corner of the cursor's square, which the rays from
its middle miss), and they keep the worst maps (`bg014_0C_c2_t00`, `bg020_0B_c3_t00` 11.8 to 12.4%), whose Pieces
don't count as wrapping.

**Recommended: C, the near part.** The only one that ends the far-side fade on every map (48 maps to 0), never shows the
cursor less than today, leaves the hidden share, Figures and holes as they are, and with the accepted hold flickers as
little as today; same decision time. To look at: its cut follows the view, so with the cursor close behind a wall it
opens only a narrow notch (page picture 3, `bg185_05_c0_t00` 270°, 6 cells), which may read like option H's slots;
and its port is bigger than B's: the fade, its 0.2 s and the hold per cell instead of per Piece, side caps switched
per cell edge, the one-layer list rebuilt as the cut moves (the decision itself is one more float per Piece).

Preview page: `analysis/ticket77/page/index.html` (5 pictures, each today / A / B / C: `bg020_11_c2_t00` 180°,
`bg170_03_c0_t00` 225°, `bg185_05_c0_t00` 270°, ticket 69's Almorica 135° and Golyat 160°; the numbers in a table).
Not measured: the game itself; units hidden behind a side cap are seen by the renderer's pictures and cursor check but
not by the Figure count (faces only).

## Comments

- 2026-12-08, the user: "yes to Q41, Q42 and Q43". Q41: side caps and the 10-degree hold, both ported in ticket 76 after 73. Q42: ticket 77 explored now, offline samples for the user to pick from, one aspect at a time. Q43: ticket 79 left for now (hidden units already show as Figures); looked at again in the game after 73.
- 2026-12-08, agent: offline samples built (A sides, B straight runs, C the near part; today for reference), numbers on all 266 maps, page `analysis/ticket77/page/index.html`. Recommended C. Question for the user: which way of limiting the fade (today, A, B or C)?

- 2026-12-08, the user (Q44, page https://claude.ai/artifact/BdbAKwPb6Z5rJgT8ZJgpX8): none of A, B or C. "No, it's too much over-engineering when we try to determine, hey, is this all really blocking something? I just like the idea of just hiding things, honestly. As opposed to always calculating what should be transparent or not. I like the fact that, for example, in BG 2011 C2 T00 [bg020_11_c2_t00], the entire corner wall just goes transparent. That's not a bad thing, because it's not just about seeing the characters, but also the rest of the map to be able to plot. You're hiding a wall where maybe that could be a strategic push, or maybe there's a tactics ogre droppable card item you have to collect, but you don't see it because of that wall. We want maximum visibility without making the map look odd, so we just remove those elements that tend to block." The far side fading is wanted, not a fault. Whole Pieces stay (ADR 0008).
