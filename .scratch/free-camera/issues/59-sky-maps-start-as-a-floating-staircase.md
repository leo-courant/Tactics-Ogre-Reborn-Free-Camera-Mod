# 59: The sky maps start as a floating staircase

**What to build:** On `bg111_01` to `bg111_12`, each column seen in a turned view hangs a limited depth under its own top, as the game's own sides do at 0°. There is no flat base. Each column's foot ends in the game's crumbling rock tile, with sky between the rock points. This is the starting shape the user then finishes by hand in the editor (tickets 60 and 61). [ADR 0006](../../../docs/adr/0006-sky-maps-floating-staircase-shaped-by-hand.md).

Decided by the user on 2026-12-07, in ticket 58's interview.

**Blocked by:** none

**Status:** done (2026-12-08): merged in dc1923b (port 5a055ad); in-game check passed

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

**Round 4, after the user's second review** (2026-12-07). The page `analysis/ticket59/page/index.html` opens with it; round 3 follows below.
- **What the user said.** Round 3 "seems perfect" apart from two spots. They added a rule: "ensure that no original tiles are removed in anything". For painted tiles: "if they painted over a surface that's getting removed that is ok."
- **Spot 1, `bg111_09` at 90° (a floating pane): cells 18,3 and 18,4**, with 18,6 beside them.
  - Cause: the pillar rule ran after the clamp. Once the clamp had brought 17,5, 17,6 and 18,6 up, these shallower cells counted as a pillar. The rule cut them to one step under their tops.
  - Fix: the pillar rule never ends a column higher than N under its top.
  - Round 3 had 23 such panes on 8 maps, some from round 2's pillar rule alone. Round 4 has none.
- **Spot 2, `bg111_11` at 90° (missing texture): cell 8,1.**
  - Cause: the second row of the game's fringe at 8,1's foot had no backing, and round 3 cut the column behind it (7,1 and 7,2), so the sky showed through that row.
  - Fix: on the sky maps only the bottom row of rock points stays open, and the rows above get the backing, as ADR 0006 says.
- **The tile audit.** It covers the game's triangles that face up (tops, ledges, steps) and are left out on turned views, over all 12 maps.
  - Today 0, round 2 0, round 3 16, round 4 4.
  - Round 3's 16 were floors under a column's top that the game shows at 0°: `bg111_09` 1,7 and 17,5, and `bg111_12` 11,0.
  - Fix (`stair_ledges`): neither the clamp nor the pillar rule ends a column above a floor in it that a camera sees. "Seen" means a ray from just above the floor, towards one of the eight camera directions, gets out past the mesh.
  - Those three columns now end just under their floors: 17,5 at 6 (round 3: 19), 1,7 at 15, 11,0 at 17. `bg111_09` 17,5 was in the user's round-3 mark; cutting it further is for the editor (ticket 60).
  - The 4 left out are `bg111_08` 5,14 and 5,16: a floor inside the tower that no view shows today (0 px at 0° and at all seven angles). Drawn, it would float under the cut tower.
- **Painted tiles.** Only `bg111_10` has any: one painted tile (9,10 +z) and 40 base cuts, and all 41 apply. The tile lands with the same corners and texture as in round 2. None is lost to a removed surface.
- **Checks, round 3 → round 4:**
  - sky through a wall: 2,911 → 2,889 px;
  - the mod's and the game's bare faces, open sides and spikes are unchanged;
  - loose pieces: 9,264 → 1,058 px.
- **Other checks.**
  - 0° is pixel-identical on all 12.
  - The other 386 of the 398 files are byte-identical.
  - The sanitizer runs clean on 22 maps.
  - The largest load is `bg111_05`: 6.0 MB.
  - `mod/edits/` and `mod/src/` are untouched.
- **The build.** It is `build/hs.r4` (`src/new`, `-DT59_SHAVE=3 -DT59_CLAMP=5`), with its output in `gen/r4`. Round 3's source is kept in `src/r3`.
- **Pages.** At the user's request, `page/index.html` now shows only what to judge: 8 pictures, the audit and the checks. Round 3's page is `page/round3.html`, and round 2's is `page/round2.html`. All under `analysis/ticket59/`.
  - On index.html: `page/r4-mark-1.jpg` and `r4-mark-2.jpg` (the user's screenshot | round 4), `r4-close-mark2.jpg`, `r4-close-held-09-17-5.jpg`, and four panes: `r4-close-pane-04-19-13.jpg`, `-06-3-10`, `-05-21-11` and `-11-2-20`.
  - Not on index.html: the other close-ups (`page/r4-close-*.jpg`: every pane, plus `held-09-1-7` and `held-12-11-0`) and the round-3 pictures (`r3-mark-NN.jpg`, `r3-bg111_NN.jpg`, `r3-bg111_10-180.jpg`).

**Round 3, after the user's marks** (2026-12-07). The page is `analysis/ticket59/page/index.html`. It opens with the user's 11 screenshots, each beside the new render, then all 12 maps. Round 2's page is `page/round2.html`.
- **The user's answer:** yes to the pillar rule, and cut more. The marks are almost all the game's own deep sides, which the pillar rule left because they are wide walls.
- **The proposal: the depth clamp.** It is one general rule in the generator (`stair_clamp`, switch `T59_CLAMP`), with no per-map list of cells.
  - On turned views, a column that hangs 5 steps or more past the map's depth N ends at N under its own top, the depth the new walls around it reach.
  - It never ends above a cliff it holds.
  - Group size and neighbours do not matter, so long walls are cut too.
  - The pillar rule (`T59_SHAVE`=3) runs after it.
  - The game's triangles below the new foot are hidden on turned views only.
  - The new last row takes the fringe tile: `stair_full_foot` now also runs for cut cells.
- **The build.** It is `build/hs.r3` (`-DT59_SHAVE=3 -DT59_CLAMP=5`), with its output in `gen/r3`. In the source, both switches still default to 0. The port sets them.
- **The threshold** comes from the shallowest mark: `bg111_07`'s rounded wall 8,17 to 11,17 at 270° hangs 5 to 6 steps past N. The other marked walls hang 6 to 25 past N.
- **Every mark is reached.**
- **What it cuts.** 454 cells on the 12 maps (round 2's 70 pillar cells included): 37, 47, 59, 53, 10, 22, 27, 24, 21, 55, 28 and 71 for `_01` to `_12`.
- **Cuts the marks don't show.** The page lists them per map.
  - The user sent no screenshots of `bg111_01` to `_06` this round, and those maps take 228 of the cuts.
  - `bg111_10`'s x = 8 wall is cut. Screenshot 01's mark takes in its end (8,2), and it hangs as deep as the marked z = 0 wall, so no general rule can keep it. If the user wants it, that is for the editor (ticket 60). The page shows it at 180°.
- **`bg111_05`** changes little (10 cells). Its 12-step skirt is 4 past N, under the threshold, so it still reads blocky.
- **Checks, round 2 → round 3**, 7 angles summed:
  - sky through a wall: 2,507 → 2,911 px. The extra pixels are the game's rounded top corners, which look the same in both rounds; the checker counts more of them because the solids behind changed. There is no hole at the new feet.
  - the mod's faces with nothing behind them: 21,790 → 21,108 px. On `bg111_10` they rise at 27,2 and 11,10: a face that was already bare is reclassified from the game's count, and an older face is uncovered.
  - open sides: 3 → 5, all on `bg111_10`. The two new ones are the same checker artefact: the cell now ends exactly at the user's base cut on its neighbour.
  - spikes: game 8 → 2, mod 23 → 20.
- **Other checks:**
  - 0° is pixel-identical on all 12.
  - The other 386 of the 398 map files are byte-identical, with and without masks.
  - The sanitizer runs clean on 22 maps.
  - `bg111_10`'s edits apply 41 of 41, with its 40 cuts.
  - The largest load is `bg111_05`: 165,516 vertices, 6.0 MB, against the 12 MB limit.
  - `mod/edits/` checksums are unchanged, and `mod/src/` is untouched.

**What was built.**
- **Which maps.** The 12 maps are recognised by their mesh key (vertex count and mesh sum), the same key that edits files and cut-out masks use. The list holds those 12 keys and nothing else: ADR 0006 names these maps, and a shape test could drift onto `bg111_13`, the `bg021` ruins or `bg022_01`.
- **Depth.** N is worked out from the mesh as the median hang of the game's sides that face open sky, with no per-map numbers. It comes out 7, 7, 6, 5, 8, 5, 7, 5, 5, 6, 5, 6 for `_01` to `_12`, the same as ticket 55's profile.
- **Columns.** Each column hangs N steps under its top, or ends where its own game side ends. There is no flat base, no smoothing, and no backing behind the bottom row (round 8's bits 1, 8 and 16 are off on these maps).
- **The foot.** The game's fringe triangles at a column's foot are kept, not hidden. New walls take the game's crumbling rock tile on their bottom row, foot-aligned; the rows above take a solid tile.

**Changes after the user's review** (same day; the page now opens with them):
- **The hole in the wall** at `bg111_01` 12,1, 180° (the user's green mark), had two causes:
  - Wall squares copied from game tiles that are only one triangle now get a whole tile behind them, except on the foot row.
  - The foot row's rock points are now backed where a block beside the cell spans that row. Without the backing, the sight through the points ran on into the deeper neighbour 13,1.
- **Red slivers.** The game's fringe spans three rows with cut-outs. On these maps, only the bottom two rows are open now, and the third has a backing.
- **Faces with sky behind them.**
  - A cell whose own game side ends higher now ends where that side ends (`bg111_06` 12,3).
  - Where the game's foot row on an open side is half a tile, that row is hidden on turned views and replaced by a whole fringe row (`bg111_07` 8,13, `bg111_11` 6,10, `bg111_04` 18,12).
- **The thin wedges** under sloped tops get the same fix. On `bg111_10` 3,13, a thin sliver is left.

**The pillar rule: built, not applied, waiting for the user's decision.**
- **Where.** It is the switch `T59_SHAVE`, off by default. `build/hs.shave` is built with it at 3; its output is in `gen/shave`.
- **The rule.** On turned views, a group of 1 to 3 touching cells whose foot hangs at least 3 steps deeper than all of its 8 neighbours ends level with the deepest neighbour. The game's triangles below are hidden on turned views only, so 0° is unchanged (checked pixel for pixel).
- **What it cuts.** It cuts 70 cells on the 12 maps, all of them the game's own deep sides: 4, 4, 8, 5, 7, 6, 5, 5, 5, 9, 1 and 11 for `_01` to `_12`. The cell lists are on the page.
- **`bg111_10`'s x = 8 wall is not cut.**
- **The user's marks:**
  - `bg111_01`: both marked pillars are cut: 14,2 (6 steps deeper than its deepest neighbour) and 18,3 with 18,4 (5 deeper).
  - `bg111_02`: two of the five are cut: 16,4 (4 deeper) and 12,1 to 12,3 (3 deeper).
  - `bg111_02`, kept: 9,0 is only 2 deeper.
  - `bg111_02`, kept: 18,1 and 18,2 have a deeper diagonal neighbour, 19,3. That cell is the front of an 8-cell line along x = 19.
  - `bg111_02`, kept: 23,8 is the front of a 13-cell line along x = 23.
  - These two lines run along the view at 135°, the way `bg111_10`'s x = 8 wall does.
- **The waterfall.** It also cuts `bg111_07` 7,9, the waterfall column. If the waterfall should stay, that cell needs an exception.

**`bg111_05` reads blocky:**
- N is 8.
- Of its 112 cells with their own game side, 72 hang exactly 12 steps at 0°. 16 hang 5 steps and 7 hang 3.
- Most of its outline is one even 12-step skirt that the staircase keeps.

**Numbers** (12 maps, 45° to 315° in 45° steps, all seven angles summed; today → new):
- sky through a wall: 3,486 → 2,507 px (review version: 8,734). Every spot is 31 px or less, except `bg111_04` 2,18 at 225° (84 px);
- the mod's faces with nothing behind them: 69,264 → 21,790 px (on the game's tall walls 3,741 → 5,257; the rest 65,523 → 16,533);
- open sides: 0 → 3, all on `bg111_10` (21,5, 23,5 and 24,5); this is a checker artefact, because the game's own faces are there;
- single-triangle spikes: the game's 6 → 8, the mod's 32 → 23.

**Other checks.**
- 0° is pixel for pixel the same on all 12, with and without the pillar rule.
- The other 386 of the 398 map files are byte-identical, with and without masks.
- The sanitizer runs clean on 22 maps (the 12 and ten others), with and without the rule.
- `bg111_10`'s edits apply 41 of 41, with its 40 cuts.
- The largest new-face load is `bg111_12`: 174,378 vertices, 6.3 MB (10.9 MB today), against the 12 MB limit.
- `mod/edits/` checksums are unchanged, and `mod/src/` is untouched.

**Faults left.**
- A thin sliver under `bg111_10` 3,13 at 270°.
- The largest faces of the mod with nothing behind them, outside the tall walls: `bg111_04` 7,26 at 315° (219 px) and `bg111_11` 1,16 at 180° (176 px).
- `bg111_01`'s textures go past 1, and the generator clamps its transparency reads there, as it does today.
- A note for later work: `analysis/ticket59/tools/gaps.py`, the geometric side-hole finder, is not reliable. Walls set back from the cell edge make it report holes that are not there.

**What remains.**
1. The user decides on the pillar rule and reviews the fixes.
2. The rule goes into `mod/src/hidden_sides.c`.
3. One look in the game.
4. Step 12 of `docs/hidden-sides-build.md`.

## Comments
- 2026-12-07, dispatcher: previews checked and published (unlabelled renders; labelled copies linked under each map): https://claude.ai/artifact/SG3bkbgmH4n2MNfqoe3RG2. Waiting for the user's review. The port into `mod/src/` also waits for ticket 64 to leave the game lane.
- 2026-12-07, the user: "ok approved" (round 4 page, https://claude.ai/artifact/SG3bkbgmH4n2MNfqoe3RG2). The depth clamp and the pillar rule go in, both on. Next: the port, then ticket 63's on top, one look in the game, and step 12 of `docs/hidden-sides-build.md`.
- 2026-12-08, dispatcher: ported with ticket 63 (59) / ticket 59 (63) in `5a055ad`, merged as `dc1923b`. In-game check (muted, save 001, maps swapped in for Almorica): `bg111_05` (0/90/135/180/270), `bg111_09` 90°, `bg014_11` 180/270: no crash, no v0 fallback. `bg111_05` turned: 5.6 MB of new faces, frame allocator 7.3–7.7 MB of 17 (11.1–11.5 before ticket 59); build 867 ms during the fade-in. Page: https://claude.ai/artifact/PKxAjWMZBxwCFyqxtF27MS (`analysis/ticket59/game/`). Known: the square panes under sky-map rounds are ticket 70.
