# 59: The sky maps start as a floating staircase

**What to build:** On `bg111_01` to `bg111_12`, each column seen in a turned view hangs a limited depth under its own top, as the game's own sides do at 0°. There is no flat base. Each column's foot ends in the game's crumbling rock tile, with sky between the rock points. This is the starting shape the user then finishes by hand in the editor (tickets 60 and 61). [ADR 0006](../../../docs/adr/0006-sky-maps-floating-staircase-shaped-by-hand.md).

Decided by the user on 2026-12-07, in ticket 58's interview.

**Blocked by:** none

**Status:** ready-for-agent (2026-12-07): previews first; nothing goes into the mod before the user has judged them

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

## Comments
