# 59: The sky maps start as a floating staircase

**What to build:** On `bg111_01` to `bg111_12`, each column seen in a turned view hangs a limited depth under its own top, as the game's own sides do at 0°. There is no flat base. Each column's foot ends in the game's crumbling rock tile, with sky between the rock points. This is the starting shape the user then finishes by hand in the editor (tickets 60 and 61). [ADR 0006](../../../docs/adr/0006-sky-maps-floating-staircase-shaped-by-hand.md).

Decided by the user on 2026-12-07, in ticket 58's interview.

**Blocked by:** none

**Status:** in progress (2026-12-07): previews ready, awaiting the user's review

## The rule (variant C of ticket 58's pictures)

- **Depth.** Every cell hangs N height steps under its own top. N is the map's median hang of the game's own sides at 0° (ticket 55's profile: 6 on `bg111_10`, 7 on `bg111_07` and `bg111_02`).
- **The game's own sides.** A cell with a side of the game's own ends exactly where that side ends.
- **What goes.** No flat base (ticket 34's round 8), no smoothing toward the edge, no stilt cap or keel (ticket 55).
- **Closed sides.** Every column is closed on its four sides, as now.
- **The foot.**
  - The game's crumbling rock tile goes at each column's foot, on the game's own sides and on the new ones, as a starting point. Which tile shows is the user's to repaint.
  - No face behind the bottom row: round 8's "backing" behind the rock points goes on these maps, so the cut-out shows sky and the bottom edge is ragged. See `analysis/ticket58/vis/page/6-bg111_10-foot-closeup.jpg`: bottom right, not bottom left.
- **Where it applies.** These 12 maps only, in one step: nothing ships in between. `bg111_13`, the `bg021` ruins and `bg022_01` keep round 8.

## Starting points

- Ticket 58's offline work: `analysis/ticket58/vis/` (`build.sh`, `tools/`). C is ticket 55's trial switches `T55=1 T55_R8=22 T55_HANG=N`, in `analysis/ticket55/src/trials/hidden_sides.c`.
- The picture page: https://claude.ai/artifact/4gwDuBeRRAfY4A4bhcrj5e (A today, B ticket 55, C this rule; for `bg111_10`, `_07` and `_02`).
- What C still shows there: the game's own tall walls (`bg111_10`'s long wall at x = 8, `bg111_07`'s waterfall) hang alone when turned. The user cuts those by hand in the editor (ticket 60). Leave them as the game has them here.

## Acceptance

- [ ] The rule above in `mod/src/hidden_sides.c`, and in the editor, which uses the same generator.
- [ ] Checks on the 12 maps at 90°, 180° and 270° (ADR 0006's measure):
  - no sky through something that should be solid;
  - no face with nothing behind it, apart from the game's own tall walls;
  - no open side, no single-triangle spike.
- [ ] Sky seen past or under the island is not a fault, and is not counted as one.
- [ ] 0° unchanged on all 12. Every other map file comes out byte for byte as today, ground and floating, with and without masks.
- [ ] The user's edits files apply untouched. `bg111_10`'s 40 `base` lines stay in its file. Where they no longer cut anything, they are harmless.
- [ ] A preview page, plain, saying at the top what is tested: the 12 maps at 90°/180°/270°, today against the new shape, with the game's 0° once per map as the reference.
- [ ] After the user accepts the previews: one look in the game (save 001, heads-up first, muted), and the frame budget on the largest map.
- [ ] `docs/hidden-sides-build.md` step 12 updated.

## Findings (2026-12-07, previews)

Offline only: the game was not run, and `mod/src/` was not touched. The work is a copy of HEAD's generator in `analysis/ticket59/src/new/`; the diff against HEAD is `analysis/ticket59/src.diff`. The preview page is `analysis/ticket59/page/index.html`.

**What was built.**
- **Which maps.** The 12 maps are recognised by their mesh key (vertex count and mesh sum), the same key that edits files and cut-out masks use. The list holds those 12 keys and nothing else: ADR 0006 names these maps, and a shape test could drift onto `bg111_13`, the `bg021` ruins or `bg022_01`.
- **Depth.** N is worked out from the mesh as the median hang of the game's sides that face open sky, with no per-map numbers. It comes out 7, 7, 6, 5, 8, 5, 7, 5, 5, 6, 5, 6 for `_01` to `_12`, the same as ticket 55's profile.
- **Columns.** Each column hangs N steps under its top, or ends where its own game side ends. There is no flat base, no smoothing, and no backing behind the bottom row (round 8's bits 1, 8 and 16 are off on these maps).
- **The foot.** The game's fringe triangles at a column's foot are kept, not hidden. New walls take the game's crumbling rock tile on their bottom row, foot-aligned; the rows above take a solid tile.

**Numbers** (12 maps, 45° to 315° in 45° steps, all seven angles summed; today → new):
- sky through a wall: 3,486 → 8,734 px;
- the mod's faces with nothing behind them: 69,264 → 29,951 px (on the game's tall walls 3,741 → 5,856; the rest 65,523 → 24,095);
- open sides: 0 → 3, all on `bg111_10` (21,5, 23,5 and 24,5); this is a checker artefact, because the game's own faces are there;
- single-triangle spikes: the game's 6 → 22, the mod's 32 → 22.

**Other checks.**
- 0° is pixel for pixel the same on all 12.
- The other 386 of the 398 map files are byte-identical, with and without masks.
- The sanitizer runs clean on all 22 floating maps.
- `bg111_10`'s edits apply 41 of 41, with its 40 cuts.
- The largest new-face load is `bg111_12`: 4.8 MB (10.9 MB today), against the 12 MB limit.

**Faults left.**
- Red slivers of sky, under 460 px each, where a game wall's rock tips meet a shorter new wall:
  - `bg111_03`: 6,25 and 17,30 at 270°;
  - `bg111_02`: 8,19 at 270° and 315°;
  - `bg111_04`: 7,25 at 90°;
  - `bg111_01`: 23,10 at 90°;
  - `bg111_06`: 4,4 at 90°.
- Faces with sky behind them: `bg111_06` 12,3, `bg111_04` 18,12, `bg111_07` 8,13 and `bg111_11` 6,10.
- Thin wedges at 270° and 315° under cells with a sloped top, e.g. `bg111_10` 3,13.
- `bg111_01`'s textures go past 1, and the generator clamps its transparency reads there, as it does today.

**What remains.** The user reviews the page. Then the rule goes into `mod/src/hidden_sides.c`, followed by one look in the game and step 12 of `docs/hidden-sides-build.md`.

## Comments
- 2026-12-07, dispatcher: previews checked and published (unlabelled renders; labelled copies linked under each map): https://claude.ai/artifact/SG3bkbgmH4n2MNfqoe3RG2. Waiting for the user's review. The port into `mod/src/` also waits for ticket 64 to leave the game lane.
