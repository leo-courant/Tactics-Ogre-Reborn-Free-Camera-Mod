# 71: Only buildings and walls count as pieces

**What to build:** A stricter test for what counts as a piece, so that wide raised blocks of ground stay solid like terrain, and only buildings, walls, towers and similar narrow raised things fade. The fade itself (ticket 67) stays as built.

Asked by the user, 2026-12-08 (dispatcher's Q36, "yes"): on the hillside town `bg000_50_c0_t00` at 200°, ticket 67 fades a whole raised grass block as one piece. Its sides show as see-through slabs crossing the grass and the units on it, which clutters the view. Picture: `analysis/ticket67/page/5-town200.jpg` (page https://claude.ai/artifact/XtBZ2HqQ5hcv91ANZ6G95A).

**Blocked by:** none. Previews first, the user decides; then the port into the mod.

**Status:** done (2026-12-08), accepted by the user: the cause was a drawing bug (ticket 73); the ground test is left out

## Today's rule (ticket 69, pick 1)

A cell standing 2+ steps above the map's heights, smoothed over a square, is part of a piece; side-touching such cells make one piece (`mod/src/fade.c`, offline reference `analysis/ticket69/src/fade.c`). Wide plateaus are meant to count as ground, but this grass block passes.

## What to do

1. **Offline (offline lane, no game):** find a test that keeps the grass block solid and still fades:
   - Almorica's castle wall;
   - the walled yard's wall;
   - the hillside town's houses;
   - the floating map's pieces.

   Candidates: the piece's width (narrow vs. wide), the share of its tops that are standable ground, the textures of its tops (roof and wall vs. grass), or a larger smoothing square. Pick one, check it on ticket 69's six scenes, and on 20 or more other battle maps for things that wrongly stop or start fading.
2. **A short preview page** (the user's rule: only what matters, about 8 pictures at most, the rest as numbers): the hillside town before/after first, then one picture per other scene that changes.
3. **After the user accepts:** port the test into `mod/src/fade.c`, check it in the game on the hillside town and Almorica, and add one in-game before/after to the page.

## Acceptance

- [x] Offline: on the hillside town at 200° the raised grass stays solid, and units it hides show as figures. The other five scenes keep their walls and houses fading. A numbers table covers the 20+ other maps.
- [ ] The user has accepted the preview.
- [ ] In the game: the same, at 60 fps. `GLOSSARY.md` and ADR 0008 updated if the meaning of "piece" changes.

## Comments

## Findings (step 1, offline, 2026-12-08)

Work folder `analysis/ticket71/` (gitignored): `src/fade.c` is ticket 69's offline reference, extended with
`VIEW` (a close-up), `NODEPTH` (faded faces drawn as the game draws them now), `GROUND` (the ground test),
`DIFF`/`FEATURES` and picture `Q` (today's pieces, kept blue, dropped red). `src/run71.py` covers the six scenes,
`src/maps20.py` the 28 other maps. Hidden Sides come from `mod/src` at this commit with the user's edits (read only).
The offline piece rule now uses the mod's 1e-3 tolerance on "2 steps". With it, the hillside town gives exactly the
game's log line (26 Pieces on 263 cells; before, the offline count was 25 on 244).

- **The grass block in ticket 67's picture is not a Piece.** It is the 30-step plateau along the map's front edge
  (x 0 to 6), and the 7 × 7 opening leaves it as ground, both offline and in the game. The see-through slabs are
  houses and blocks *behind and below* it, faded for the cursor at (18, 15) and the units down in the town. In the
  game they are drawn over the plateau's grass and its cliff top: the faded draw is not hidden by the solid map in
  front of it. Offline, drawing the faded layer without the depth test (`NODEPTH=1`) reproduces ticket 67's capture
  exactly, down to the house seen through the cliff's top on the right. Every offline page (ticket 69) had the
  test, which is why none showed this. Likely cause in `fade_group`: `blend_begin(cmd, 0x80, 0x02, a)` clears flag
  0x02, assumed to be "depth writes". If 0x02 is the depth test itself, clearing it takes the test away. To check in
  step 3. If the depth test can't be kept, the layer raster could drop faded faces behind opaque ones instead.
- **Today's rule does make ground into Pieces, but not there.** The cliff edge under that plateau counts as 7 thin
  Pieces, 1 to 7 cells each, 13 to 16 steps tall. Terrain steps and rock lumps on many maps count too.
- **The ground test (picked):** from the ground beside a Piece, step onto its cells without ever stepping up
  (0.05 step of rounding slack), at most 2 rings in. A Piece reached on two thirds or more of its cells is ground;
  any other Piece stays whole. Rejected on the way: an unlimited flood (it took whole ramparts level with a
  terrace on `bg320_31` and `bg008_02`, and a house on `bg000_06`); trimming cell by cell (it cut houses in half
  on `bg000_06`); a 0.5-step slack (it crept up sloped roofs: Golyat's house). The sloped-tops share, the flush-edge
  share and the width (largest square inside) didn't separate houses from ground on the town.
- **Six scenes** (ticket 69's cursor and soldiers, `analysis/ticket71/scenes71.json`). The pieces on each map go
  from today to the test as follows: Almorica 9 → 7, the town 26 → 15, the yard 3 → 1, `bg111_10` 10 → 3 (7 rock
  columns), Golyat 5 → 3. The Pieces fading are the same in every scene except Golyat 160° (3 → 2, a one-cell
  ledge), and so are the soldiers seen and the figures. Share of the map's pixels changed by the drawing fix: town
  3.5%, Almorica 180° 0.1%, `bg111_10` 0.1%, Golyat 0.2%, the others 0. Changed by the ground test: Golyat 0.5%,
  the others 0. The town close-up (ticket 67's view) changes on 11.5% of the picture.
- **28 other battle maps** (`maps20.json`): pieces 221 → 145, cells 3,149 → 2,907 (242 to ground, 60 of them 6+
  steps tall), 6 maps unchanged. 76 of today's Pieces are dropped whole, 5 of them 6+ cells and 6+ steps. Cells
  where a hidden soldier is shown whole by a fade, summed at 90/180/270: 5,135 → 5,088 (−0.9%). Nothing newly
  fades. Built-looking parts that the test makes ground: a fort's round tower level with its rampart
  (`bg014_0B_c2_t00`), merlons along a terrace edge (`bg320_31_c7_t00`), a ruin's wall block (`bg175_06_c0_t00`);
  possibly thin columns beside a ledge (`bg320_43`, `bg320_68`) and a block on `bg021_02`. Two stepped areas of
  the town stay Pieces (the test doesn't catch them).

Preview page: `analysis/ticket71/page/index.html` (6 pictures, the town before/after first, then numbers).

- 2026-12-08, agent: steps 1 and 2 done. The question for the user: accept both changes (faded faces hidden by
  what stands in front, and the ground test), or the drawing fix alone? Nothing in `mod/src/` yet.

- 2026-12-08, the user (dispatcher's Q39, page https://claude.ai/artifact/3y7dmcDKoJzk1D2Zch5VLG): "yes". The drawing bug (faded faces drawn over the solid map in front of them) becomes ticket 73, built and checked in the game after 72. The ground test is left out; it comes back only if the hillside town still looks cluttered after 73. Step 3 (the port) is not done. The user added: "your tests are running on these few selected maps, which is a good selection, but we will also later have to figure out how to apply this logic to every single map." That is ticket 74.
