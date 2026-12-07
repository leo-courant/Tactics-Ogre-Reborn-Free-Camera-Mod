# 55: A floating map's turned sides look like the default view's: the bottom climbs, no flat base

**What to build:** On a floating map, a side seen in a turned view looks the way the game draws the map's own sides in the default view: each column's side ends a short way under its top, in the crumbling rock fringe, so the bottom climbs and falls with the terrain. No flat base reaching down to the island's deepest point.

Asked by the user, 2026-12-07, after ticket 53's in-game page of `bg111_10`, with two screenshots in `analysis/ticket55/user/`:
> "this side angle i show in the screenshot is a floating island. you can see the map climbing up and having no bottom to it (the bottom also climbs). but when turned, for that very same face, it gains that entire face and bottom. ideally, it is consistent with the default view. where the bottom also climbs. the 2 views aren't consistent, and the game's default is much better."

- `1-default-view-bottom-climbs.png`: the game's starting view. The island's right side steps up with the terrain; each column hangs a short way under its top and ends in crumbling rocks; under them, sky.
- `2-turned-view-full-face.png`: a turned view of the same kind of face: one tall wall straight down to the flat base.

**Blocked by:** ticket 58 (the Hidden Sides interview)

**Status:** wontfix (2026-12-07): replaced by ticket 59 (ADR 0006) after ticket 58's interview; not built

## What this reverses, and what it keeps

- **Reverses ticket 34's round 8 flat base** (and ticket 50's, which applied it to the `bg021` ruins). Round 8 made every block of an island reach its deepest underside on the user's request of the same morning ("we want the map blocks to all start at the same y"). Seeing it in the game, the user now prefers the default view's look. Ticket 54 (fringe along the flat base) is dropped for this.
- **Keeps** what the user asked for in ticket 34 and still holds:
  - no sky slots between columns and no faces with nothing behind them (no "2D faces that are bare");
  - no single-triangle spikes; the jagged ends were the half-drawn tiles, not the fringe (the fringe at the bottom "looks great");
  - every side at least one cell deep;
  - 0° exactly the unmodded game; ground maps byte for byte as today;
  - ticket 48's base cuts in `mod/edits/` (e.g. `bg111_10`'s bridge) still apply, or become unnecessary and harmless.
- On 2026-11-29 the user said: floating maps should "rise, like a floating island"; a base down to the lowest point "is like turning a slim and slick body into a cube".

## The measure (the agent turns this into checks)

- **Consistency with the default view:** for each side a turned view shows, its depth under its top, column by column, matches how deep the game's own sides hang at the default view on that map (e.g. mirror the depth profile of the game's +x/+z sides onto the -x/-z sides the mod builds). The agent measures the game's own depth profile per map first.
- The fringe ends each side as the game's do.
- Ticket 34's checker on the holes, slits, bare faces, single triangles and depth checks.
- Look at `bg111_10` from the user's angles first: the turned view of the island side should read like picture 1.

## Findings (2026-12-07)

Offline only: a copy of HEAD's generator, no `mod/src/` edits, no game. The user's word of the same day: the 0° view is always good, so it is neither checked nor shown; one 0° picture of `bg111_10` stays on the page as the reference the turned sides must match.

- **Preview page:** https://claude.ai/artifact/6Zt9MpPEB6nRTvoxpjzhaB (private). `bg111_10` first (the user's two pictures, the game's 0° as reference, then 90°/180°/270° today against the proposal), then every floating map at 90°/180°/270°, then the numbers.
- **Work:** `analysis/ticket55/` (gitignored): `src/hidden_sides.c` (the proposal), `src.diff` (against HEAD), `src/trials/hidden_sides.c` (the trial switches), `tools/` (gen, chk, census, san, profile, teeth, page).

### The game's own profile (measured first)

For every outer side (no top beyond it), how far it hangs under its top, in height steps (`tools/profile.py`, `prof_all.py`). "Game, Default View" is the game's +x/+z sides at 0°; "same as at 0°" counts the game's sides that hang the same at a turned view (within a quarter step); the mod's sides are the -x/-z ones it builds, counted against the game's own p10–p90 range.

- On `bg021_01`, `_02`, `_03` and `_06` every game foot is at y = 0: the game's own bottom is one flat line. The slope of foot over top (Theil–Sen) is 0 there.
- On the `bg111` maps the feet follow the tops: slopes from 0.56 to 1. Each column hangs 4 to 12 steps under its top (p25 to p75); cliffs and the waterfall reach deeper.
- Today the turned views keep almost none of that: the flat base hangs the game's sides to the island's deepest point (e.g. `bg111_03`: 2 of 93 sides as at 0°).

**head**

| Map | Default View, game (+x, +z): p25 / p50 / p75 | Turned, game's sides | same as at 0° | Turned, mod's sides (-x, -z) | in the game's p10-p90 |
|---|---|---|---:|---|---:|
| bg021_01_c0_t00 | 11 / 11 / 13 | 11 / 11 / 13 | 56/56 | 11 / 19 / 19 | 68/76 |
| bg021_02_c0_t00 | 14 / 14 / 14 | 14 / 14 / 14 | 28/28 | 14 / 14 / 19 | 29/52 |
| bg021_03_c0_t00 | 14 / 14 / 14 | 14 / 14 / 14 | 36/36 | 14 / 14 / 14 | 46/60 |
| bg021_04_c3_t00 | 11 / 11 / 11 | 12 / 12 / 12 | 3/36 | 12 / 12 / 12 | 0/60 |
| bg021_05_c3_t00 | 11 / 11 / 11 | 13 / 14 / 15 | 13/114 | 13 / 14 / 16 | 15/134 |
| bg021_06_c0_t00 | 13 / 14 / 16 | 13 / 14 / 15 | 109/114 | 14 / 14 / 16 | 107/134 |
| bg021_99_c0_t00 | 2 / 5 / 5 | 2 / 5 / 7 | 35/51 | 2 / 2 / 5 | 54/56 |
| bg022_01_c0_t00 | 7 / 11 / 11 | 11 / 11 / 14 | 33/149 | 11 / 11 / 14 | 94/159 |
| bg111_01_c0_t00 | 5 / 7 / 12 | 12 / 14 / 15 | 1/56 | 14 / 15 / 22 | 13/67 |
| bg111_02_c0_t00 | 5 / 7 / 12 | 12 / 14 / 16 | 2/69 | 14 / 18 / 22 | 19/83 |
| bg111_03_c0_t00 | 5 / 6 / 12 | 12 / 17 / 19 | 2/93 | 16 / 19 / 20 | 19/95 |
| bg111_04_c0_t00 | 4 / 5 / 11 | 6 / 9 / 10 | 4/105 | 7 / 9 / 14 | 86/117 |
| bg111_05_c0_t00 | 5 / 8 / 12 | 12 / 16 / 18 | 1/84 | 16 / 17 / 19 | 22/116 |
| bg111_06_c0_t00 | 4 / 5 / 8 | 6 / 7 / 20 | 5/53 | 7 / 22 / 30 | 20/57 |
| bg111_07_c0_t00 | 4 / 7 / 12 | 11 / 18 / 26 | 0/30 | 18 / 29 / 33 | 5/37 |
| bg111_08_c0_t00 | 4 / 5 / 6 | 5 / 5 / 17 | 12/66 | 8 / 17 / 28 | 23/73 |
| bg111_09_c0_t00 | 4 / 5 / 6 | 5 / 5 / 7 | 11/69 | 5 / 12 / 28 | 36/72 |
| bg111_10_c0_t00 | 5 / 6 / 12 | 7 / 7 / 20 | 3/95 | 7 / 7 / 31 | 33/95 |
| bg111_11_c0_t00 | 4 / 5 / 6 | 5 / 6 / 12 | 17/56 | 6 / 13 / 21 | 24/60 |
| bg111_12_c0_t00 | 5 / 6 / 12 | 13 / 15 / 20 | 4/86 | 14 / 18 / 22 | 8/117 |
| bg111_13_c0_t00 | 12 / 12 / 12 | 12 / 12 / 13 | 46/82 | 12 / 13 / 13 | 38/92 |
| bg206_01_c0_t00 | 1 / 1 / 8 | 2 / 2 / 8 | 0/7 | 15 / 15 / 15 | 0/11 |

**p**

| Map | Default View, game (+x, +z): p25 / p50 / p75 | Turned, game's sides | same as at 0° | Turned, mod's sides (-x, -z) | in the game's p10-p90 |
|---|---|---|---:|---|---:|
| bg021_01_c0_t00 | 11 / 11 / 13 | 11 / 11 / 13 | 56/56 | 11 / 19 / 19 | 68/76 |
| bg021_02_c0_t00 | 14 / 14 / 14 | 14 / 14 / 14 | 28/28 | 14 / 14 / 19 | 29/52 |
| bg021_03_c0_t00 | 14 / 14 / 14 | 14 / 14 / 14 | 36/36 | 14 / 14 / 14 | 46/60 |
| bg021_04_c3_t00 | 11 / 11 / 11 | 11 / 11 / 11 | 36/36 | 11 / 11 / 11 | 46/60 |
| bg021_05_c3_t00 | 11 / 11 / 11 | 11 / 11 / 11 | 114/114 | 11 / 11 / 11 | 111/134 |
| bg021_06_c0_t00 | 13 / 14 / 16 | 13 / 14 / 16 | 114/114 | 14 / 14 / 16 | 105/134 |
| bg021_99_c0_t00 | 2 / 5 / 5 | 2 / 5 / 5 | 50/51 | 2 / 2 / 5 | 55/56 |
| bg022_01_c0_t00 | 7 / 11 / 11 | 7 / 11 / 11 | 149/149 | 7 / 11 / 11 | 145/159 |
| bg111_01_c0_t00 | 5 / 7 / 12 | 5 / 7 / 12 | 56/56 | 8 / 12 / 14 | 46/67 |
| bg111_02_c0_t00 | 5 / 7 / 12 | 5 / 7 / 12 | 68/69 | 6 / 11 / 13 | 70/83 |
| bg111_03_c0_t00 | 5 / 6 / 12 | 5 / 6 / 12 | 93/93 | 6 / 11 / 12 | 82/95 |
| bg111_04_c0_t00 | 4 / 5 / 11 | 4 / 5 / 11 | 101/105 | 5 / 8 / 12 | 95/117 |
| bg111_05_c0_t00 | 5 / 8 / 12 | 5 / 8 / 12 | 83/84 | 6 / 11 / 12 | 97/116 |
| bg111_06_c0_t00 | 4 / 5 / 8 | 4 / 5 / 8 | 49/53 | 5 / 8 / 12 | 44/57 |
| bg111_07_c0_t00 | 4 / 7 / 12 | 4 / 7 / 12 | 30/30 | 12 / 19 / 21 | 15/37 |
| bg111_08_c0_t00 | 4 / 5 / 6 | 4 / 5 / 6 | 65/66 | 5 / 9 / 13 | 31/73 |
| bg111_09_c0_t00 | 4 / 5 / 6 | 4 / 5 / 6 | 65/69 | 4 / 6 / 20 | 45/72 |
| bg111_10_c0_t00 | 5 / 6 / 12 | 3 / 5 / 10 | 72/95 | 3 / 6 / 22 | 36/95 |
| bg111_11_c0_t00 | 4 / 5 / 6 | 4 / 5 / 6 | 54/56 | 5 / 10 / 14 | 40/60 |
| bg111_12_c0_t00 | 5 / 6 / 12 | 5 / 6 / 12 | 85/86 | 6 / 9 / 12 | 96/117 |
| bg111_13_c0_t00 | 12 / 12 / 12 | 12 / 12 / 12 | 82/82 | 12 / 12 / 12 | 81/92 |
| bg206_01_c0_t00 | 1 / 1 / 8 | 2 / 2 / 8 | 2/7 | 14 / 14 / 14 | 11/11 |

### The rule (the proposal)

1. **Edge columns keep the game's depth.** A cell whose game side faces nothing (the island's outline) ends exactly where that side ends. Its stock sides look the same at a turned view as at 0°.
2. **Other columns follow the edge.** foot = slope × top + rest. The rest is weighted 1/distance² over the edge cells within 3 cells (the nearest one when none is that close). The slope is the map's own: the median slope between pairs of edge cells, clamped to 0..1. So the bottom climbs and falls with the tops, and a ruin with a flat bottom keeps a flat bottom. At least one cell deep (round 6's `mt`), never shallower than a game side the cell has.
3. **No stilts of the mod's own, no lone deep columns.** A non-edge cell hangs at most 2 steps below its shallowest 8-neighbour (stilt cap). It ends at most 2 steps above its deepest 8-neighbour (keel: the body deepens in steps behind the game's deep columns). Where both can't hold, the keel wins.
4. Then the existing attachments (cliffs reach the lower top in front). No round 5 taper, no round 6 smoothing, no round 8 flat base. Round 8 keeps exact front fill, whole tiles and the backing behind the rock points; the rock points now stay on the bottom row (`R8_MODE` 31 → 22). Ticket 48's cuts run as before.

Code: `T55_MODE 1` in the copy; the round 6 path stays behind `else`, as the file keeps its earlier rounds. One new per-cell array, `edge`, set in `build_bottoms` beside `own`.

Tried and dropped (all with the checker and pictures): a fixed hang under each top (fins and stilts); a keel without the stilt cap (corner stilts); feet carried from the front (stripes); IDW of all the game's feet (buried and ledge faces dragged the bottom down); no keel (dangling waterfall pillars); 4-neighbour drop 3 (corner stilts). Without the backing behind the rock points (`R8` bit 16 off), the rock fringe looks more like picture 1 up close. But loose pieces go from 2,363 to 21,773 px (`bg021_04` 8.8k, `bg021_05` 4.7k, `bg022_01` 4.3k, `bg021_01` 2.1k), so it stays on.

### Numbers (ticket 34's checker, 90°/180°/270° summed, 22 maps)

| Check | Today | Proposal | Notes |
|---|---:|---:|---|
| Open sides with no face | 0 | 1 | `bg111_10`, by the bridge cut |
| Sides under one cell deep | 61 | 70 | +3 `bg111_06` (cell 12,3), +6 `bg111_11` (cells 8,9 / 8,10 / 8,15). The base table has them 7–8 steps deep, but the checker's column reading stops 1–1.4 steps under the top. Not run down |
| Single-triangle spikes | 271 | 243 | |
| Single triangles on the bottom row | 40 | 23 | |
| Sky holes, px | 66,658 | 195,753 | Mostly sky between the island's pieces, which the game's own view also shows |
| of which under a block, px | 18,585 | 46,320 | `bg111_05` 16.8k, `bg111_13` 14.2k (11.1k today) |
| Slits, px | 3,475 | 6,271 | |
| Slivers, px | 0 | 97 | `bg111_02` 51, `bg111_05` 46 |
| Gaps between columns, px | 19,742 | 40,571 | |
| Loose pieces, px | 2,363 | 2,363 | |
| Stilts, px | 885 | 123,001 | 40,215 of them the game's own columns. The mod's: `bg111_03` 19k, `bg111_07` 20k, `bg111_09` 20k, `bg111_11` 11k, `bg111_08` 5k; thin strips that read as wall steps in the pictures |
| Teeth | 1 | 106 | 69 of them the game's own column feet (`tools/teeth.py`), 43 the mod's |
| Bare faces, px | 277,332 | 289,743 | |
| See-into, px | 460,804 | 431,491 | |
| Fins, px | 1,992,398 | 1,965,296 | |
| Volume under the islands | 29,079 | 12,015 | |

### What is kept

- **Ground maps:** all 379 non-floating map files byte for byte today's, with and without the cut-out mask (758 runs, `tools/census.sh`, HEAD's generator against the proposal: new faces, 0° faces, hidden list, turned-only list).
- **`bg021_01`, `_02`, `_03`:** byte for byte today's (their game bottom is flat).
- **Painted tiles:** applied as before on every map the user painted. One exception: `bg021_04`, the night copy of `bg021_03`, which carries its painting over (ticket 24). 136 of 242 land there, against 167 today. The 31 lost tiles were on the old base's bottom row, one step below the game's own bottom, which the proposal no longer builds. `bg021_03` itself: 225 of 242, as today.
- **Ticket 48's cuts:** `bg111_10` 41 of 41 edits, 40 cuts, as today.
- **Frame budget:** largest `bg111_12`, 198,438 new vertices, 7.1 MB (today 302,688, 10.9 MB); limit 12 MB.
- **Sanitizers:** address and undefined-behaviour clean on all 22 floating maps (with masks, painted tiles, tile recording, base table).

### What remains

- The mod's -x/-z sides end in a row of rock points, not the game's tall light crumbling-rock texture of picture 1. Which texture a new face shows is ticket 16/46's matter; a ticket if the user wants it.
- The shallow sides on `bg111_06`/`bg111_11` and the open side on `bg111_10`: not run down.
- To port: the copy's diff into `mod/src/hidden_sides.c` (after ticket 46's port, which holds the file now). Then re-run the census and the in-game look.

- 2026-12-07, the user (on reopening the floating maps): "I'm not satisfied with the result ... a lot of the maps have lost their relief ... their silhouette ... these sky maps where they looked like crumbling islands ... got reduced to these large cubic brutalist maps". The whole Hidden Sides question goes to a grilling session (ticket 58); this proposal is held as one of its notes and is not ported.
- 2026-12-07, ticket 58's interview: on the offline pictures (variant B, https://claude.ai/artifact/4gwDuBeRRAfY4A4bhcrj5e) the proposal still reads mostly as a block. The user picked the floating staircase (variant C) on 7 of 8 screenshots and B once (`bg111_10` at 90°). Replaced by ticket 59 (starting shape) and tickets 60 and 61 (hand shaping in the editor); [ADR 0006](../../../docs/adr/0006-sky-maps-floating-staircase-shaped-by-hand.md).
