# 63: Rounded towers get square backs when turned

**What to build:** Seen turned, a rounded corner's new back sides follow its curve, as the game's front does at 0°: no square corner under a round top. This is on every map with rounded game sides (57 battle maps, `analysis/ticket63/count.tsv`), the castles first.

Found on 2026-12-07 by ticket 58's offline pictures (an agent's finding; the user has not looked yet). On the `bg014` castle maps (17 of them) and `bg105_03` to `_05`, the game's sides at 0° are rounded. The mod's turned sides are flat and square-cornered. Example: `analysis/ticket58/bg014_0B_c2_t00-0-vs-turned.jpg`.

**Blocked by:** none

**Status:** done (2026-12-08): merged in dc1923b (port 5a055ad); in-game check passed

## Notes

- The rounded faces are not on the grid's lines. The generator builds −x/−z sides on the grid, so a tower's back is a square corner.
- ADR 0003 already names maps with walls off the grid's axes (`bg006_01`) as needing their own rule.
- 37 maps have some game sides off the grid that ticket 58's profile could not measure: `analysis/ticket58/table.tsv`.

## Acceptance

- [ ] On a copy of the generator (not `mod/src/` until the user accepts the previews): the −x/−z sides of a rounded corner follow the round top's outline, mirrored from the game's own rounded front faces, textured like them.
- [ ] Closed: no sky through the tower, no face with nothing behind it, no slit where the curve meets the straight wall.
- [ ] 0° unchanged on every map. Maps with no rounded sides come out byte for byte as today.
- [ ] The user's edits files still apply. Painted tiles on a rounded corner's back may no longer land; count them per map and say which.
- [ ] Works with ticket 59's sky-map rule too: the sky maps have rounded corners. The port goes after 59's, and the agent says how the two diffs meet.
- [ ] A preview page, plain, saying at the top what is tested: today against the new backs at 90°/180°/270° on the five castle maps of the triage page, with close-ups, plus two other maps from the count.

## Findings

2026-12-07, an agent (previews only: nothing in `mod/src/` or `mod/edits/`, no game run). Work in `analysis/ticket63/fix/` (gitignored): the generator copy `src/hidden_sides.c`, its diff against HEAD `src.diff` (two hunks), the page `page/index.html`.

- **The rule** (one function, `r63_round_backs`, run after the other walls; HEAD's code is untouched apart from that call). The game's rounded corners are found as arcs (two flat facets a quarter circle, normals off the grid). Where a solid has a round on its −x side (facing −x+z) and one on its −z side (facing +x−z), its hidden −x−z corner is square today. It gets a round made from the game's own facets: the solid's +x+z round turned half way, or one of the seen sides' rounds mirrored (whichever matches most of the corner's height steps), with their textures and vertex colours, step by step. The square walls there go. A square wall in front of the game's own −x+z or +x−z round also goes, where the round closes the solid at its heights. Lids close the foot of a round where a square part stands below it. Nothing is set per map.
- **Kept square:** steps where a neighbour stands against the corner, where the cell past the open square is a pit the map encloses, and, on floating maps, steps below the game's own rounds.
- **Round 2, after the user's review** (their arrows: `analysis/ticket63/user/`, bg014_11 at 180° and 270°):
  - The square edges came from one guard: a round was skipped when the cell past its square was empty, so the view would not run down into a pit. The arrowed edges stand on the map's border, where the empty cells lead off the map. The guard now holds only for a gap the map closes all round (`r63_outside`). Every arrowed edge is round now but one.
  - That one is the low narrow block at 270° (cell 9,8). Its edge is square in the game itself: at 0° the game draws its front flat to that corner. Rounding it would change the game's own face, so it stays.
  - Another builder's thin backing panel stood behind the old square walls. Where the square went, it showed as stripes across the round (bg111_07). It now goes too, one whole height step at a time, where the game's round is solid (no see-through texels) and covers that step.
  - Painted tiles are carried over in the generator (the edits files are only read). A tile painted on a square back that a round replaced is laid on the round face at the same place, with the same source (`r63_apply_edits`, run before `apply_edits`).
  - bg006_01's bare lowest step is fixed: bare 3,489 → 393 px.
  - The 180° sky wedges are left as they are: they are sky past the outline where the square stood up past a lower top.
  - bg014_04's stripe is left, as the user said.
  - A checker slip from round 1 is fixed: 11 maps (bg111_01, _03, _04, _06 to _09, _11 to _13, bg021_05) had broken atlas links and were counted as 0, so the round-1 totals left them out. They are in now.
- **Checks**, over 59 maps at 45° to 315° (`tools/cmp.py`, `tmp/cmp-final.txt`), HEAD → new, in pixels:
  - sky through the rounded corners: 28,578 → 15,427;
  - holes: 222,448 → 200,815;
  - slits: 12,574 → 12,088;
  - bare: 526,688 → 446,877;
  - see-into: 536,129 → 525,080;
  - 0°: unchanged on every map.
- **Census:** all 398 map files, with and without masks, with the painted tiles. 336 come out byte for byte as at HEAD. 62 differ: the rounded maps, their other times of day, and two castle halls that are no battles (bg202_01, bg205_01). Sanitizer build: clean on all 62. `mod/edits/` checksums: all 248 unchanged.
- **Painted tiles:** 1,112 painted tiles were on square walls that are now gone. 520 land on the new rounds. 592 cannot: they were on walls in front of the game's own rounds, where the game's round shows and is not repainted. Round 1 lost 573, with none carried over. The outer-border rule removes more walls, so more tiles are affected. Per map (`tmp/lost.txt`):
  - bg006_01: 44 land, 23 not (of 568 painted)
  - bg008_01: 14 land, 18 not (of 225 painted)
  - bg008_02: 17 land, 17 not (of 710 painted)
  - bg008_04: 0 land, 18 not (of 439 painted)
  - bg014_02: 32 land, 4 not (of 122 painted)
  - bg014_03: 28 land, 14 not (of 113 painted)
  - bg014_04: 51 land, 51 not (of 188 painted)
  - bg014_05: 18 land, 6 not (of 95 painted)
  - bg014_06: 30 land, 32 not (of 123 painted)
  - bg014_07: 0 land, 10 not (of 100 painted)
  - bg014_08: 20 land, 35 not (of 173 painted)
  - bg014_09: 49 land, 57 not (of 375 painted)
  - bg014_0A: 9 land, 15 not (of 276 painted)
  - bg014_0B: 46 land, 31 not (of 298 painted)
  - bg014_0C: 11 land, 17 not (of 54 painted)
  - bg014_0D: 8 land, 10 not (of 85 painted)
  - bg014_0E: 0 land, 51 not (of 234 painted)
  - bg014_0F: 0 land, 6 not (of 24 painted)
  - bg014_10: 46 land, 46 not (of 282 painted)
  - bg014_11: 26 land, 50 not (of 140 painted)
  - bg014_12: 18 land, 9 not (of 41 painted)
  - bg021_01: 14 land, 8 not (of 235 painted)
  - bg021_03: 0 land, 27 not (of 242 painted)
  - bg021_04: 0 land, 20 not (of 242 painted)
  - bg105_05: 0 land, 4 not (of 1194 painted)
  - bg105_07: 39 land, 3 not (of 396 painted)
  - bg105_09: 0 land, 10 not (of 207 painted)
- **Ticket 59:** the two diffs touch different lines. Ticket 59's applies first to HEAD and ticket 63's after it with no fuzz (`merge59/`). The merged build is sanitizer clean. Against ticket 59 alone on bg111_01 to _12:
  - holes: 633,346 → 640,780 (+1.2%, mostly bg111_05, where the round no longer hides the map's own gap);
  - slits: 15,209 → 16,943;
  - bare: −34%;
  - see-into: −24%.
- **Faults left:**
  - At 180°, small sky wedges show beside a round, past the outline: bg008_02, _03, bg014_0B, _0E, bg021_01, bg105_03, bg111_01, _02, _11, _12, 55 to 210 px each.
  - bg021: the game's own rounds have see-through edge texels. With the square behind them gone, 1 px lines show into the solid at the joints: see-into +8% on bg021_02, under +1% on bg021_03, _04, _06. The bg021_02 seam is one of these.
  - bg111_07 (cell 8,17): the round's lowest two steps have a see-through fringe. A sliver of the ledge under it shows at 225° and 270°, about 1,000 px.
  - Round tops are painted a little wider than the eight-sided rounds, so a sliver of top overhangs, as on the game's own corners.

## Comments

- 2026-12-07, an agent: pictures for the decision at `analysis/ticket63/page/index.html` (offline renders at HEAD: bg014_12, _10, _0C, _11, _04, each with tower close-ups; rounded game sides are on 57 battle maps, not only bg014 and bg105).
- 2026-12-07, the user, on the triage page (https://claude.ai/artifact/FupSscc1qDqbnzBBfNtCcW): "squarebacks on rounded towers bother me enough to fix." Ready for an agent, previews first.
- 2026-12-07, an agent: previews ready at `analysis/ticket63/fix/page/index.html` (offline renders at 45° to 315°, 0° as reference; bg014_12, _10, _0C, _11, _04 with tower close-ups, plus bg105_06 and bg111_05). Findings above.
- 2026-12-07, an agent: round 2 after the user's review is at the same page, `analysis/ticket63/fix/page/index.html`. A section at its top, "What changed since your review", has before/after crops at the arrowed spots. The square edges are rounded (one rule: the map's outside counts as open air), the painted tiles are carried onto the rounds, and the listed faults are fixed or explained. Findings above.
- 2026-12-07, the user: "ticket 63 is approved" (round 2 page, https://claude.ai/artifact/7d7zZMVukQGRq2LyXMuBEc). Next: port `analysis/ticket63/fix/src.diff` into `mod/src/hidden_sides.c` after ticket 59's, one look in the game, then commit.
- 2026-12-08, dispatcher: ported with ticket 63 (59) / ticket 59 (63) in `5a055ad`, merged as `dc1923b`. In-game check (muted, save 001, maps swapped in for Almorica): `bg111_05` (0/90/135/180/270), `bg111_09` 90°, `bg014_11` 180/270: no crash, no v0 fallback. `bg111_05` turned: 5.6 MB of new faces, frame allocator 7.3–7.7 MB of 17 (11.1–11.5 before ticket 59); build 867 ms during the fade-in. Page: https://claude.ai/artifact/PKxAjWMZBxwCFyqxtF27MS (`analysis/ticket59/game/`). Known: the square panes under sky-map rounds are ticket 70.
