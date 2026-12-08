# 82: Walkable raised ground stays solid

**What to build:** Since ticket 81, every Piece that hides walkable ground fades at every turned angle. That includes blocks of raised ground: a terrace, a raised floor, a cliff's rim that you can walk onto. On `bg320_64_c4_t00` at 45°, 5 of the 12 fading Pieces are raised floor, so the ground the units stand on turns half see-through and the map reads as muddy (ticket 81's in-game page, pictures 6 and 7). Use ticket 71's ground test so these Pieces stay solid: from the ground beside a Piece, if you can step onto two thirds of its cells without ever stepping up, it is ground, not a Piece. Walls and houses keep fading as in 81. Units hidden behind raised ground show as Figures, as with any terrain.

Asked by the user, 2026-12-08 (dispatcher's Q48, "yes"). The ground test's definition and offline code are in ticket 71 ("The ground test (picked)", `analysis/ticket71/`). Ticket 74 measured it under the old rule: 767 of 2,130 Pieces became ground, on 223 maps, with the hidden play area up 1.0 point on average.

**Blocked by:** none (offline first, then the game lane).

**Status:** done (2026-12-08), accepted by the user

## What to do

1. **Offline, all 266 maps,** with ticket 81's rule as shipped:
   - how many Pieces become ground;
   - play area hidden, with and without the test;
   - share of the picture faded, and ticket 81's "veil" flag (more than half the picture faded);
   - holes, flicker with the hold, and the decision's time.
   Check that no house or wall is taken for ground: list the largest Pieces the test turns into ground, and look at a few.
2. **Port** into `mod/src/fade.c`, computed once per map when the Pieces are built. Check it offline against step 1 (0 differences).
3. **In the game:** `bg320_64_c4_t00` at 45°, `bg019_01_c1_t00` at 315°, Almorica and the hillside town at 180°; 60 fps; nothing fades at 0°.
4. **Short preview page:** at most 6 pictures, ticket 81 vs now; the rest as numbers.

## Acceptance

- [x] Offline numbers over all 266 maps; no wall or house turned into ground among the largest cases.
- [x] Ported, offline match 0 differences, in-game checks as above.
- [x] ADR 0008, ticket 69's spec, `docs/mod.md` and `GLOSSARY.md` updated (the GLOSSARY line added by the dispatcher).

## Findings (step 1, offline, 2026-12-08)

Work folder `analysis/ticket82/` (gitignored). It uses ticket 81's maps and Hidden Sides (`maps/` and `gen/` link to
`analysis/ticket81/`). Nothing changed since ticket 81's run: `mod/edits/`, `hidden_sides.c` and `build_pieces` are the same.
- **Code.** `ref/fade.c` is ticket 81's offline `fade.c` (`analysis/ticket81/shipped/`). It adds `ground71`, ticket 71's ground
  test copied from `analysis/ticket71/src/fade.c` (0.05 step of slack, 2 rings, two thirds; `NOGROUND=1` leaves it out). It
  runs after the Pieces are found and before their fade starts are worked out. `build/sweep82` is ticket 81's
  `src/sweep81.c` built on it. The new rule's sets and the measures come from ticket 81's renderer, `render81`, with
  `GROUND=1`, which is ticket 71's own code. Scripts: `src/run82.py` (`--time`: one core), `src/summarize82.py` (`table.tsv`,
  `summary.json`, `ground.json`), `src/review82.py`, `src/close82.py` and `src/compare82.py` (pictures), and `src/grid82.py`
  (a Piece's heights as text).
- **Checks.** With `NOGROUND=1`, the sweep gives ticket 81's run on all 266 maps (`src/base82.sh`). With the test, its
  Pieces and fade starts match ticket 71's code in `render81` cell by cell on all 266 maps. `decide_fast` equals the plain
  decision at all 71 angles of every map.

| all 266 maps, 45° to 315° | ticket 81 | with the ground test |
|---|---|---|
| Pieces (maps with none) | 2,130 (7) | 1,363 (12) |
| Pieces made ground: count, cells, maps | — | 767, 2,220 cells, 223 maps (753 of them faded under 81 at some angle) |
| play area hidden (%), mean / worst angle | 14.2 / 27.3 | 15.2 / 28.3 |
| maps where hidden rises 2+ / 5+ points | — | 105 / 24 (most: `bg016_02_c1_t00` 225°, 20.9 → 30.1%) |
| maps with 40%+ hidden (worst angle) | 55 | 60 |
| units a Figure, a unit on every cell (%) | 8.7 | 9.6 |
| Pieces fading at one angle, mean | 5.8 | 4.0 |
| play cells fading (%) | 22.3 | 20.8 |
| picture under the faded layer (%), mean / worst angle | 31.0 / 39.7 | 29.8 / 38.4 |
| veil: more than half the picture faded (maps) | 89 | 83 (6 drop out, none added) |
| holes, 1%+ of the picture (maps) | 33 | 32 |
| blinks over a full turn, 10° hold: maps / per turn | 128 / 0.91 | 84 / 0.55 |
| decision + one-layer list, one core (ms): mean / worst | 0.52 / 2.84 | 0.46 / 2.31 |

The 6 maps that are no longer veiled: `bg008_03_c0_t00`, `bg105_02_c0_t00`, `bg105_09_c0_t00`, `bg111_10_c0_t00`,
`bg120_09_c0_t00` and `bg302_08_c0_t10`. The counts match ticket 74's fault 4 (767 Pieces, 2,220 cells, 223 maps, +1.0
point hidden).

**The largest cases, checked by eye** (`analysis/ticket82/review/`: close-ups from four sides, the Piece ringed). 26 Pieces,
from the largest, the tallest, the cases ticket 71 named, and the maps of houses (the hillside town, `bg000_06_c0_t00` and
Golyat):
- **14 are terrain:** terraces, ledges, cliff columns, a quay, and the raised floor of `bg320_64_c4_t00` (Piece 9 of 12,
  16 cells). The largest case, `bg150_01_c0_t00` Piece 5 (19 cells), is a terrace edge.
- **1 is a bridge deck:** `bg115_02_c0_t00`, a paved road on arches.
- **11 are wall or tower sections** whose top is level with a walkable rampart, roof or terrace beside them:
  `bg005_01_c0_t00` (a section of a castle wall's walkway, 12 cells), `bg005_02_c0_t00` (a keep's roof edge),
  `bg008_02_c0_t00` (a rampart edge with a round bastion), `bg014_0B_c2_t00` (a round tower level with its rampart),
  `bg019_63_c6_t00` and `bg020_13_c6_t00` (pilasters on large walls), `bg120_03_c0_t00` (a tower top), `bg120_07_c0_t00`
  (a rampart section), `bg175_06_c0_t00` (a ruin's wall block with windows), `bg320_31_c7_t00` (merlons along a terrace)
  and `bg320_68_c7_t00` (a wall block). Ticket 71 noted three of these (`bg014_0B`, `bg320_31`, `bg175_06`).
- **No house.** The 5 checked on the hillside town are cliff columns and ledges. The ones on `bg000_06_c0_t00` and Golyat
  are a ledge, a step and a quay.

In each wall case, the rest of the wall is already plain terrain in ticket 81, because it is wider than the 7 × 7 opening.
Only the narrow section was a Piece. Ticket 81 fades it on its own, as a see-through block inside a solid wall. With the
test it stays solid like the rest of the wall, and units behind it show as Figures.

**Stopped before the port,** as asked for this case. Review page (8 pictures, not published):
`analysis/ticket82/review-page/index.html`.

## Findings (steps 2 to 4, 2026-12-08)

- **Port.** `mod/src/fade.c`: `ground_test()` runs in `build_pieces` once the Pieces are found and before their fade
  starts, once per map on the worker thread. It is ticket 71's test: 0.05 step of slack, 2 rings, two thirds; a Piece made
  ground is dropped whole and the rest are renumbered in order (out of memory, the Pieces stay as found). The per-map log
  line now says `N more ground`. `mod/build.sh` passes; the build is byte-identical to the tested DLL
  `analysis/ticket82/dinput8-tested.dll` (sha256 `43cb1eed…`).
- **Offline match: 0 differences on all 266 maps** (`analysis/ticket82/port/`, `out-port/check.txt`): `mod/src/fade.c`
  built for the host against step 1's reference, 18,886 bare decisions, 37,772 held states (3,696 of them differ from the
  bare decision, so the hold is exercised) and 23,469 Piece cells with their fade starts, plus one decision kept at rest
  for 10 frames. Decision timing on one core: mean 0.24 ms, worst 1.96 ms (`bg105_05_c0_t00` 175°), against ticket 81's
  0.29 / 2.36.
- **In the game** (save 001, muted; each map swapped in for Almorica's files; ticket 81's DLL and the new one, the same
  turn and view). The map's log line, the Pieces fading at the view checked, and a sweep 5° to 355° every 5° with the
  fading set compared against the offline run:

| map, view | Pieces (81 → 82) | made ground | fading at the view (81 → 82) | sweep vs offline | fps | slowest decision |
|---|---|---|---|---|---|---|
| `bg320_64_c4_t00` 45° | 12 → 5 | 7 | 9 → 4 | 71 of 71 same | 60.01 | 1.40 ms |
| `bg019_01_c1_t00` 315° | 4 → 1 | 3 | 4 → 1 | 71 of 71 same | 59.97 | 0.40 ms |
| Almorica `bg003_01_c0_t00` 180° | 9 → 7 | 2 | 8 → 7 | 71 of 71 same | 60.01 | 0.54 ms |
| hillside town `bg000_50_c0_t00` 180°, 90°, 270° | 26 → 15 | 11 | 24/18/24 → 14/14/14 | 71 of 71 same | 60.01 | 1.69 ms |

  Nothing fades at 0° (`bg320_64`, Almorica, the town). A free stick turn holds 60.00 fps (Almorica, and the town: slowest
  decision 1.69 ms, slowest frame of the fade 2.0 ms). `bg120_07_c0_t00` loads with 10 Pieces, 1 more ground, as offline,
  but its battle runs long AI turns before the player's, so no pair was taken there.
- **Game folder restored** as in tickets 76 and 81: no `dinput8.dll` and no `tor-free-camera-edits` left, the ini and log put
  back, Almorica's two map files restored and their hashes checked against `found/state.txt`, the saves hashed before and
  after (`saves-before.sha256` = `saves-after.sha256`). The game is stopped. Disk: 82 GB free throughout.
- **Page** (4 before/after pairs from the game, not published): `analysis/ticket82/page/index.html`, built by
  `src/game82.py` (circles set by hand from the difference map, `tmp/dbg.py`, each checked in a full-size crop).

## Comments

- 2026-12-08, agent: step 1 done offline (Findings above, page `analysis/ticket82/review-page/index.html`). The test keeps
  terraces and raised floors solid. It also keeps 11 of the 26 cases checked solid that are wall or tower sections level
  with a walkable top. No house is among them. Nothing ported yet.
  - Question for the user: keep the ground test as it is, so those wall and tower sections stay solid with the rest of their
    walls? Or should walls keep fading even where their top is walkable? Recommended: keep the test as it is (one rule,
    whole Pieces; the rest of each wall is already solid).

- 2026-12-08, the user (Q50, page https://claude.ai/artifact/JQfZ7SmGFeMddm1xyxcPc3): "yes". The ground test stays as it is: wall and tower stretches whose top is a walkway stay solid with the rest of their wall.

- 2026-12-08, agent: steps 2 to 4 done (Findings above). Ported, 0 differences offline on all 266 maps, the game matches the offline sets on four maps at 60 fps, and the game folder is restored. Page for the user's review: `analysis/ticket82/page/index.html` (4 pairs from the game, before left, after right).

- 2026-12-08, dispatcher: checked offline that no castle wall the user wanted gone stays solid: the walled yard `bg019_04_c4_t00` 180° (its wall still one Piece and fades; the 3 → 1 drop is two stair ledges) and `bg020_11_c2_t00` 180° (no change). Pictures in `analysis/ticket82/check-walls/`.

- 2026-12-08, the user: "82 accepted" (page https://claude.ai/artifact/DgRePiJ2ngm8WjGaAeU5rY).
