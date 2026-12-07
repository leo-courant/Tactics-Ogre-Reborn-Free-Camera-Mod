# 63: Rounded towers get square backs when turned

**What to build:** Seen turned, a rounded corner's new back sides follow its curve, as the game's front does at 0°: no square corner under a round top. This is on every map with rounded game sides (57 battle maps, `analysis/ticket63/count.tsv`), the castles first.

Found on 2026-12-07 by ticket 58's offline pictures (an agent's finding; the user has not looked yet). On the `bg014` castle maps (17 of them) and `bg105_03` to `_05`, the game's sides at 0° are rounded. The mod's turned sides are flat and square-cornered. Example: `analysis/ticket58/bg014_0B_c2_t00-0-vs-turned.jpg`.

**Blocked by:** none

**Status:** in progress (2026-12-07): previews being built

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

## Comments

- 2026-12-07, an agent: pictures for the decision at `analysis/ticket63/page/index.html` (offline renders at HEAD: bg014_12, _10, _0C, _11, _04, each with tower close-ups; rounded game sides are on 57 battle maps, not only bg014 and bg105).
- 2026-12-07, the user, on the triage page (https://claude.ai/artifact/FupSscc1qDqbnzBBfNtCcW): "squarebacks on rounded towers bother me enough to fix." Ready for an agent, previews first.
