# 81: Walls and houses fade whenever they hide walkable ground

**What to build:** Today a Piece fades only while it hides the cursor or a unit (ticket 67), so the fade changes as the cursor moves. The user wants it simpler, with as much of the map visible as possible: a Piece fades whenever it hides any walkable ground from the current angle, wherever the cursor is. The fade then depends only on the view. It is worked out again as the view turns, with ticket 76's 10-degree hold and the 0.2 s fade. Nothing fades at 0°. Everything else stays as accepted: whole Pieces (ADR 0008, ticket 77 closed), 50% alpha in one layer, the dark caps and side caps, the depth test (73), and Figures for units that terrain hides.

Asked by the user, 2026-12-08 (dispatcher's Q45, "yes"), after ticket 77: "I just like the idea of just hiding things, honestly. As opposed to always calculating what should be transparent or not. ... it's not just about seeing the characters, but also the rest of the map to be able to plot. You're hiding a wall where maybe that could be a strategic push, or maybe there's a tactics ogre droppable card item you have to collect, but you don't see it because of that wall. We want maximum visibility without making the map look odd, so we just remove those elements that tend to block."

**Blocked by:** none for the offline check (offline lane). The port and the game check use the game lane.

**Status:** done (2026-12-08), accepted by the user

## What to do

1. **Offline, all 266 battle maps** (ticket 74's harness, the shipped `mod/src/fade.c` at HEAD with 73 and 76). Run the new rule at 45° to 315°. "Walkable ground" means every cell with a top (ticket 74's approximation). Decide up front how much of a cell must be hidden for it to count. Measure against today's rule:
   - play area still hidden;
   - share of the map fading;
   - see-through holes;
   - flicker over a full turn with the hold;
   - the decision's time.
   Flag maps that "look odd": for example, more than half the map's raised cells fading, or a map left bare.
2. **The same run with ticket 79's 11 × 11 opening** (buildings wider than 7 × 7 count as Pieces). The user's reason for this ticket ("remove those elements that tend to block") may cover them. Recommend one of the two.
3. **Short preview page:** at most 8 pictures, today vs the new rule (and the variant where it matters), on the maps where the difference is largest plus Almorica and the hillside town. Everything else as numbers.
4. **After the user's yes:** port it into `mod/src/fade.c` (simplify; drop what the cursor and units no longer need, but keep Figures). Check it in the game, together with ticket 74's step 5 spot checks: the worst maps of this run, and the raised ground of ticket 71 / 74's fault 4, which the user wanted looked at in the game after 73.

## Thresholds (fixed before the run, 2026-12-08)

Fixed after a harness test on 3 maps (Almorica, the hillside town, `bg111_06_c0_t00`) and before the run on all 266.

- **A cell counts as hidden by a Piece** when the Piece lies in front of at least **2 of the cell's 5 points** (its
  middle and the four points 0.3 from it diagonally, on its top: today's cursor points), about a third of the cell.
  As today, only a face at least 2 steps above the cell's top counts, and not the cell's own column. A Piece doesn't
  fade for its own cells (its tops fade with it, so fading shows nothing of them). The same with 1 point of 5 is
  measured for the record.
- **Looks odd**, per map, at any of 45° to 315° (every 45°):
  - **bare**: more than half of the map's raised cells (the cells of its Pieces) fade at once;
  - **veil**: the faded layer covers more than half of the map's picture.
  A map is flagged odd if bare or veil. Reported with it: whether today's rule reaches the same in a battle.
- **Faults, as in tickets 74 and 76:** holes (1%+ of the picture see-through inside the map); a blink (a Piece fading
  or coming back for 10° or less, every 5° over a full turn, with the 10° hold); a decision over 4 ms.
- **Today**, three ways: a battle (the cursor and 16 units on random play cells, 4 scenes an angle); the cursor alone
  (mean over every play cell); a unit on every cell (the most today's rule can fade).
- **Largest difference:** play area hidden, today's battle (mean of its 4 scenes) minus the new rule, at the angle
  where it is largest.

## Findings (steps 1 to 3, offline, 2026-12-08)

Work folder `analysis/ticket81/` (gitignored).
- **Code.** `src/sweep81.c` includes `mod/src/fade.c` at HEAD `f14d20a` (tickets 73 and 76; the snapshot is in
  `shipped/`, and `var11/` is the same with `OPEN_R 5`). It is built for the host with ticket 74's stubs. Today's
  decision is the shipped `mark_hiders`. The new one is `decide_new`, the only change. `src/render81.c` is ticket 74's
  renderer with the depth test, caps and side caps. It also takes one fade set per picture and gives the share of the
  picture under the faded layer.
- **Hidden Sides.** Generated from HEAD's `hidden_sides.c` (with ticket 75), using a read-only copy of the user's edits
  (`edits/`, exported from `mod/edits/` by ticket 74's `edits.py`). They were deleted after the run; `src/gen.sh`
  rebuilds them.
- **Checks.** On all 266 maps the Pieces and fade starts are the same in the mod's code and in the renderer, for both
  7 × 7 and 11 × 11.
- **Runs.** `src/build.sh`, then `src/run81.py` (`--time` for the timings, on one core), `src/summarize81.py`
  (`table.tsv`, `summary.json`), `src/pics81.py` and `src/page81.py`.

| all 266 maps, 45° to 315° | today, cursor alone | today, a battle | today, a unit on every cell | new rule | new rule, 11 × 11 |
|---|---|---|---|---|---|
| play area hidden (%), mean / worst angle | — | 18.2 / 31.0 | 14.0 / 27.3 | 14.2 / 27.3 | 10.0 / 19.3 |
| maps with 40%+ hidden (worst angle) | — | 68 | — | 55 | 15 |
| play cells fading (%) | 4.4 | 15.0 | 23.6 | 22.3 | 33.6 |
| raised cells fading at once (%), mean / worst angle | — | 63 / 83 | — | 79 / 95 | 83 / 96 |
| picture under the faded layer (%), mean / worst angle | — | 22.9 / 34.4 | — | 31.0 / 39.7 | 40.4 / 49.6 |
| odd: bare / veil (maps) | — | 242 / 80 | — | 259 / 89 | 259 / 140 |
| holes, maps with 1%+ (worst angle) | — | 24 | 33 | 33 | 54 |
| units a Figure, a unit on each cell (%) | 8.8 (its own fade) | — | — | 8.7 | 5.6 |
| blink in a full turn, 10° hold | 3.4% of cursor cells | — | — | 128 maps (0.9 a turn) | 87 maps (0.5 a turn) |
| blink, no hold | 22.7% of cursor cells | — | — | 215 maps (6.2 a turn) | 182 maps |
| decision (ms), mean / worst map | 0.43 / 4.7 (cursor + 24 units) | — | — | 0.27 / 1.9 | 0.31 / 1.9 |

What the columns and rows mean:
- **Columns.** "A battle" is the cursor and 16 units on random play cells, 4 scenes an angle. The play area is every
  cell with a top, with 16 points on each. Nothing faded hides 34.0% (57.8% at the worst angle).
- **Bare and veil:** whether the map passes the "looks odd" thresholds fixed above, at its worst angle.
- **Blinks.** Today's are counted per cursor cell. The new rule has no cursor, so its blinks are counted per map.
- **Decision.** This is `decide_fast`: rays through a grid of the Pieces' faces only, skipping Pieces already fading
  and stopping above the highest Piece still solid. It gives the same answer as the plain version at all 71 angles of
  every map, with both openings. The plain version takes 3.3 ms on average and up to 25 ms (`bg111_10_c0_t00`),
  which would go over the frame budget while turning. The one-layer list adds at most 1.4 ms. No map goes over 4 ms.

Findings:
- **The new rule is today's most, all the time.** Its picture is almost exactly today's with a unit on every cell
  (hidden 14.2% against 14.0%), whatever the cursor does. That is 4.0 points less hidden than today in a battle on
  average (6.6 points at the worst angle), and up to 19 points (`bg300_53_c0_t00` 270°).
- **Nearly every raised Piece fades in a turned view.** Every Piece 2 or more steps tall hides the ground behind it, so
  79% of raised cells fade on average and 95% at the worst angle.
  - The "bare" threshold flags every map that has Pieces (259 of 259), so it can't pick out odd maps. Today in a battle
    reaches it on 242 maps.
  - The hillside town at 200° fades 25 of its 26 Pieces (today: 4).
- **Veil, the discriminating threshold.** 89 maps are more than half see-through at some angle (today in a battle: 80);
  on 10 of them today never gets there.
  - The biggest jumps for little gain: `bg019_01_c1_t00` 315° (52% of the picture faded, today 0%, 3 points less
    hidden) and `bg320_45_c4_t00` 315°.
- **The cell threshold barely matters.** Counting 1 point of 5 gives the same sets at every angle on 202 maps, and
  hidden 14.15% against 14.17%.
- **Holes are unchanged from today's most** (33 maps, the same as a unit on every cell).
- **Blinks.** A map blinks more often than a still cursor does today, because the rule watches every cell. With the
  hold: 0.9 blinks a turn, on 128 maps, mostly small Pieces (1.8% of play cells on average). Not measured: a 15° hold.
- **11 × 11 (ticket 79)** buys 4.1 points less hidden (40%+ maps 55 → 15, Figures 8.7% → 5.6%). The cost:
  - a third more of the map fading (22% → 34% of play cells);
  - 51 more maps more than half see-through (140);
  - 21 more maps with holes (54);
  - raised ground and hillsides fading as blocks (page picture 1, right).
  Its best case is `bg020_0E_c5_t00` 180°: 57% → 6% hidden.

**Flagged as looking odd:** bare on all 259 maps with Pieces (all of them, so not a selection). Veil on 89 maps, and
on 10 of those today in a battle never gets there: `bg105_09_c0_t00`, `bg008_03_c0_t00`, `bg008_04_c0_t00`,
`bg302_08_c0_t10`, `bg019_42_c4_t00`, `bg000_0B_c2_t00`, `bg016_15_c1_t00`, `bg105_02_c0_t00`, `bg151_01_c0_t00`,
`bg120_09_c0_t00` (by the largest rise over today; the full list is in the page's table). Pictures 6 and 7 are the
largest rises at one angle (today reaches half the picture on those maps only at other angles). With 11 × 11, veil on 140.

**Recommended: the new rule without the 11 × 11 opening.** It gives today's most at all times with the simplest rule.
By the thresholds fixed before the run, 11 × 11 adds 51 veiled maps and 21 with holes for 4 points of play area. Wide
buildings keep their units as Figures, as the user chose for ticket 79 (Q43). The thing to judge in the pictures: almost
every wall and house goes 50% once the view turns (pictures 1, 5, 6). The rule as asked can't avoid that.

**For the port (step 4):**
- The decision depends only on the view. Compute it when the view changes (cached at rest), with `decide_fast`.
- Drop the cursor and units from the decision, and the hold's drop on a moved cursor or unit (`who`).
- Keep the Figures (`still_hidden` per unit) and the 10° hold.

**Preview page:** `analysis/ticket81/page/index.html`. It has 8 pictures, each with today, the new rule and 11 × 11
side by side:
- 1 to 3: the largest gains (`bg300_53_c0_t00` 270°, `bg320_25_c1_t00` 135°, `bg105_06_c0_t00` 90°);
- 4 and 5: Almorica 180° and the hillside town 200° (ticket 69's scenes);
- 6 and 7: the two that may look odd (`bg019_01_c1_t00` 315°, `bg320_45_c4_t00` 315°);
- 8: where 11 × 11 changes most (`bg020_0E_c5_t00` 180°).
Then the numbers, the flagged maps, and every map in a closed table.

**Not measured:**
- the game itself;
- jump rules (walkable means any cell with a top);
- Figures behind side caps (faces only, as in ticket 77).

## Step 4: the port and the game check (2026-12-08)

**What was built** (`mod/src/fade.c`):
- **The decision** (`decide`) is `decide_fast` from the offline run. It casts rays from 5 points on every cell with a
  top through a grid of the Pieces' faces only (`F->pg`), skips Pieces already fading and stops above the highest Piece
  still solid (`ptop`). A Piece fades when it lies in front of 2 of a cell's 5 points (`HIDE_POINTS`).
- **Worked out when the view changes.** The decision is cached on the view (eye direction, rule, turned, hold). The
  Figures are cached on the view and the units. At rest nothing is worked out again.
- **Removed:** the cursor (`BATTLE_CURSOR`, the cursor and offset fields), the unit height test (`UNIT_H`, `UNIT_TILE`),
  `mark_hiders`, `hide_hit`, and the hold's drop when the cursor or a unit moved. The units are read only for the
  Figures (`battle_units`).
- **Kept:** the 10° hold, the 0.2 s fade, 50% in one layer, caps and side caps, the depth test, nothing at 0°, Figures.
- `tools/memscan/fade.py` reads the new fields: `decisions`, `decide_ms`, `decide_ms_max`.
- ADR 0008, ticket 69's spec, `docs/mod.md` and `GLOSSARY.md` describe the new rule.

**Checks offline** (`analysis/ticket81/port/`: `ref81.c` is the offline rule, `port81.c` the mod's `fade.c` with
stubs, `check.sh` diffs them):
- All 266 maps, 5° to 355° every 5°: **0 differences**, both for the bare decision (18,886) and for the held state
  turning up and down through `frame()` (37,772). 6,653 held states differ from the bare decision, so the hold was
  exercised. 7 maps have no Pieces.
- Decision on one core: 0.28 ms on average, 2.30 ms at worst (`bg000_50_c0_t00` 185°); none over 4 ms. At rest: 1
  decision in 10 frames.

**Checks in the game** (save 001, muted, maps swapped in for Almorica's files, angles with `yaw.py`; "before" is
`analysis/ticket76/dinput8-tested.dll`, HEAD's build, in a separate run):

| map (Pieces) | angle | fading before | fading now | Figures | picture changed | decision ms |
|---|---|---|---|---|---|---|
| Almorica (9) | 90° / 180° / 270° | 1 / 3 / 2 | 5 / 8 / 7 | 0 / 2 / 1 | 2.7 / 3.5 / 3.4% | 0.56 / 0.27 / 0.25 |
| hillside town (26) | 90° / 180° / 200° / 270° | 2 / 5 / 6 / 6 | 18 / 24 / 25 / 24 | 2 / 7 / 9 / 2 | 7.8 / 4.9 / 5.0 / 4.8% | 1.62 / 3.37 / 2.39 / 1.34 |
| `bg019_01_c1_t00` (4) | 45°…315° | — | 1, 1, 2, 2, 4, 4, 4 | | 8.8% at 315° vs off | ≤ 0.27 |
| `bg320_45_c4_t00` (5) | 45°…315° | — | 4, 4, 4, 3, 4, 3, 3 | | 15.5% at 315° vs off | ≤ 1.05 |
| `bg300_53_c0_t00` (17) | 45°…315° | — | 12, 17, 17, 17, 16, 15, 13 | | 7.5% at 270° vs off | ≤ 1.34 |
| `bg320_64_c4_t00` (12) | 45°…315° | — | 9, 10, 12, 11, 12, 10, 9 | | 7.3% at 45° vs off | ≤ 1.42 |

- **Same as offline:** Almorica 71 of 71 angles (a 5° sweep), `bg300_53_c0_t00` 71 of 71, the town 70 of 71, and all
  45° steps on the other three maps. The one difference: the town at exactly 90.0°, where Piece 6 fades offline but
  only from 91° in the game. At a Quarter Angle the rays run through cell corners and a grazing hit tips on the last
  digit of the eye vector (noted in ADR 0008; nothing to fix).
- **60 fps** while turning on every map (stick turns and sweeps: 60.0 to 60.2 fps). Turning works out a decision on
  every frame (299 in 300); the slowest is 3.37 ms in the town (the whole frame's fade work 3.89 ms).
- **0°** after Reset Camera: nothing fades (Almorica, the town, `bg320_64_c4_t00`); Figures still show.
- **Raised ground** (ticket 71 / 74's fault 4) on `bg320_64_c4_t00`: ticket 71's ground test calls 7 of its 12 Pieces
  ground. At 45° 5 of them fade (41 of the 86 fading cells), at 135°, 180° and 225° 46 cells. They now fade at every
  turned angle, not only while they hide a unit.

**DLL:** `analysis/ticket81/dinput8-tested.dll` (sha256 `2c46323d…`), byte-identical to the committed build.

**Preview page:** `analysis/ticket81/page-game/index.html`: Almorica 180° and the town 200° before and now,
`bg019_01_c1_t00` 315° (veil), `bg320_64_c4_t00` 45° fade off and now (raised ground), `bg300_53_c0_t00` 270°.

**State left:** the game is stopped. The game folder is as found: no DLL or edits folder, ini and log put back,
Almorica's two map files restored and hash-checked against `found/state.txt`, saves hashed before and after
(unchanged). `mod/edits/` was only read.

## Acceptance

- [x] Offline table over all 266 maps and a preview page; the user picks.
- [x] Ported; in the game: Almorica, the hillside town `bg000_50_c0_t00` and the worst flagged maps, at 90°, 180° and 270°, plus a turn; 60 fps; nothing fades at 0°.
- [x] ADR 0008, ticket 69's spec, `docs/mod.md` and `GLOSSARY.md` updated.

## Comments

- 2026-12-08, agent: steps 1 to 3 done offline (Findings above, page `analysis/ticket81/page/index.html`).
  - Recommended: the new rule without 11 × 11.
  - Question for the user: the new rule, with or without the 11 × 11 opening? The port and the game check (step 4) wait
    for the pick.

- 2026-12-08, the user (Q47, page https://claude.ai/artifact/6WsRZNThn5nszNu5cwqCzJ): "new rule without wide buildings, go ahead". The 7 × 7 opening stays; port with the faster decision (rays tested against Pieces only, Pieces already fading skipped).

- 2026-12-08, agent: step 4 done (above). The port matches the offline rule on all 266 maps (0 differences); in the
  game 60 fps, decision at most 3.4 ms (the town), nothing at 0°. Page `analysis/ticket81/page-game/index.html`.
  - Question for the user: raised ground (blocks of ground 2+ steps high) counts as a Piece and now fades at every
    turned angle (`bg320_64_c4_t00`: 5 of 9 fading Pieces at 45°). Keep it in the fade, or keep it solid using ticket
    71's ground test (those blocks would hide some ground again)?

- 2026-12-08, the user: "yes to Q48 and Q49, 81 accepted" (page https://claude.ai/artifact/KjjacXEsorw2aLMQVEeaWY). Q49: a map where every Piece fades at some angle (bg019_01_c1_t00 at 315°) is accepted. Q48: walkable raised ground stays solid, using ticket 71's ground test: ticket 82.
