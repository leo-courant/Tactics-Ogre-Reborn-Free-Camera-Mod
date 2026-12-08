# 74: The fade, checked on every battle map

**What to build:** The fade rule (ticket 67, picks in ticket 69) already runs on every map, with nothing set per map. Until now it has only been checked on six scenes and the 28 maps of ticket 71. This ticket checks it on every battle map, finds the maps where it does something wrong, and turns each kind of fault into a fix of the rule (not a per-map exception) or a ticket.

Asked by the user, 2026-12-08: "your tests are running on these few selected maps, which is a good selection, but we will also later have to figure out how to apply this logic to every single map."

**Blocked by:** none for the offline sweep (offline lane). Its in-game spot checks wait for 73.

**Status:** done (2026-12-08): offline sweep done; the in-game spot checks moved to ticket 81

## What to do

1. **Offline, every battle map:** all 266 distinct geometries of ticket 49 (its list), at 45°, 90°, 135°, 180°, 225°, 270° and 315°. Use the mod's own piece code (`mod/src/fade.c`, built for the host) where possible, so the sweep tests what ships, and draw with the depth test (ticket 73's fix). For each map, measure:
   - how much of the play area the fade uncovers (ticket 49's measure, with units on every standable cell);
   - what is still hidden after the fade;
   - how many pieces there are, how big, and what share of the map fades;
   - the time the per-frame decision would take, against the frame budget.
2. **Flag what looks wrong,** by rules decided up front, for example:
   - a piece covering a large share of the map;
   - a fading piece whose top is mostly standable ground;
   - a cell still hidden behind a piece that doesn't fade;
   - a fade that changes a lot between neighbouring angles (flicker);
   - over the frame budget.
3. **Group the flagged maps by kind of fault,** with one picture per kind (the user's rule: only what matters, about 8 pictures at most, everything else as numbers).
4. **For each kind,** propose one fix of the rule, checked on the whole set, or write a ticket for it. No per-map exceptions, no manual steps per map.
5. **After 73:** in-game spot checks on 3 to 5 of the worst flagged maps.

## Acceptance

- [x] A table over every battle map, in the ticket's work folder, summarised in the ticket: uncovered share, still hidden, pieces, frame time.
- [x] Faults grouped by kind, each with one picture, a proposed rule fix or a ticket number.
- [x] A short preview page for the user.
- [x] Nothing per map. `mod/edits/` untouched.
- [ ] Step 5: in-game spot checks after 73.

## Comments

## Findings (steps 1 to 4, offline, 2026-12-08)

Work folder `analysis/ticket74/` (gitignored). `src/sweep.c` includes `mod/src/fade.c` at `4526a03` unchanged
(snapshot in `shipped/`, stubs in `shim/`) and runs its own `fade_prepare`, `mark_hiders`, `still_hidden` and
`layer_list` on every map: what ships. `src/render.c` is ticket 71's offline renderer with the depth test on (as 73
will draw), fed the mod's fade sets; its Pieces and fade starts equal the mod's on every cell of all 266 maps.
Hidden Sides from `mod/src` at `4526a03` with the user's edits (copied read only). Angles 45 to 315 every 45°,
pitch 30; flicker every 5° over a full turn; timings on one performance core (`taskset -c 0`), the shipped code built
for Linux. "Everyone" = a unit on every play cell (ticket 49's play area: every cell with a top). Table:
`analysis/ticket74/table.tsv` (one map a line); `src/gen.sh` (Hidden Sides, deleted after the run), then
`src/run.py`, `src/summarize.py` rebuild it.

| over 266 maps (15 floating) | mean over angles | worst angle, mean | worst angle, worst map |
|---|---|---|---|
| play area hidden, nothing faded (%) | 34.0 | 57.7 | 85.9 |
| play area hidden, everyone's fade (%) | 14.0 | 27.2 | 73.3 |
| uncovered by the fade (points) | 20.0 | 34.7 | 77.2 |
| still hidden by plain terrain (%) | 13.1 | 25.3 | 64.7 |
| still hidden by a Piece not fading (%) | 0.9 | 2.8 | 23.1 |
| play cells fading, everyone (%) | 23.6 | 25.9 | 55.6 |
| play cells fading, cursor alone, mean over cells (%) | 4.4 | 8.5 | 37.5 |
| cells whose unit stays a Figure, everyone (%) | 8.6 | 21.0 | 71.1 |
| decision, cursor + 24 units + one-layer list (ms) | 0.7 | 1.2 | 5.4 |
| decision, 64 units, slowest of 20 (ms) | 1.9 | 3.4 | 17.8 |

Pieces: 8.0 a map on average (at most 26), 7 maps have none; they cover 26% of the play cells.

Flags were fixed before the run (`src/summarize.py`'s docstring). The kinds of fault, worst first:

1. **See-through holes where a faded Piece leans on higher ground** (241 maps with 1%+ of the picture, worst
   angle; 3.10% of the picture on average). Where a Piece touches ground solid above its fade start (a pillar
   against a wall, two steps of one Piece), the map has no face between them: fading opens a window into the
   ground, the backdrop shows. **Fix, checked on every map: side caps** (dark walls closing those sides while the
   Piece fades): 241 → 34 maps, 3.10% → 0.18%, play area hidden unchanged on every map. Port: **ticket 76**.
2. **Flicker while turning** (95 maps where a quarter of the cursor cells see a blink: a Piece fading or coming
   back for 10° or less, cursor still; 21.5% of all cursor cells). **Fix, checked on every map: a 10° hold** (a
   Piece keeps fading until the view has turned 10° past where it last hid): 21.5% → 3.3% of cells, 95 → 1 maps,
   fading share over a turn 4.11% → 4.52% of the play cells. Port: **ticket 76**.
3. **A whole Piece fades, its far side too** (44 maps where 5%+ of the map fades behind the cursor, worst angle;
   rampart rings, room walls; worst `bg020_11_c2_t00` 13.4%). No rule fix yet: **ticket 77** (previews: split a
   Piece into runs of wall).
4. **Raised ground counted as a Piece** (131 maps where a Piece of 4+ cells that ticket 71's ground test calls
   ground fades). Fix: **ticket 71's ground test**, checked on every map: 767 of 2,130 Pieces become ground
   (2,220 cells, 223 maps); play area hidden with everyone's fade +1.0 point on average (+2.0 at the worst angle,
   at most +9.2; those units become Figures). The user left it out until 73 is in the game: step 5. No new ticket.
5. **Plain terrain hides much** (43 maps with 40%+ of the play area hidden by plain terrain after everyone's fade,
   worst angle; mostly the maps' own cliffs seen from behind, some buildings wider than the 7 × 7 opening, e.g.
   `bg120_05_c0_t00`'s tower, 58% at 180°). By the rule as picked (H″: terrain never fades, Figures). Also, 47 maps
   keep a Figure on 5%+ of cells because of a Piece's part below its fade start. Checked: an 11 × 11 opening takes
   the 43 maps to 7 (hidden after the fade 14.0% → 9.8%) but Pieces grow from 26% to 38% of the play cells:
   **ticket 79**, the user's choice.
6. **The decision's time on the sky maps** (8 maps over 4 ms with 24 units or 8 ms with 64; `bg111_06_c0_t00` at
   180°: 5.4 ms and 17.8 ms; 0.19 ms a cell for `mark_hiders`). Two exact speed-ups tried, no gain. **Ticket 78**:
   check 60 fps in the game first.

Preview page: `analysis/ticket74/page/index.html` (5 pictures, one per kind; kind 6 is numbers only; every map's
numbers in a closed table at the end). Not measured: the game's own frame time around the decision (timings are offline);
standable cells are approximated by every cell with a top (no jump rules); the flicker uses the cursor alone.

- 2026-12-08, agent: steps 1 to 4 done offline; tickets 76 to 79 written. Questions for the user (page): side
  caps yes or no; the 10° hold yes or no (both ticket 76); tickets 77, 78, 79 now or later. Step 5 waits for 73:
  spot checks on `bg320_53_c5_t00` 90°, `bg007_02_c0_t00` 150° to 200°, `bg020_11_c2_t00` 180°, `bg320_64_c4_t00`
  45° (the ground test), `bg111_06_c0_t00` 180° (fps).


- 2026-12-08, the user: "yes to Q41, Q42 and Q43". Q41: side caps and the 10-degree hold, both ported in ticket 76 after 73. Q42: ticket 77 explored now, offline samples for the user to pick from, one aspect at a time. Q43: ticket 79 left for now (hidden units already show as Figures); looked at again in the game after 73.

- 2026-12-08, dispatcher: step 5 (in-game spot checks) moves into ticket 81, which changes the rule first (the user's yes to Q45). This ticket's offline sweep stays as the baseline.
