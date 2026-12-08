# 70: On the sky maps, rounded corners leave square panes hanging

**What to build:** On `bg111_01` to `bg111_12`, seen turned, no square piece hangs alone under or beside a rounded corner. The rounds of ticket 63 and the floating staircase of ticket 59 close together the way each closes alone.

Found on 2026-12-08 by the agent porting tickets 59 and 63 (commit `5a055ad`, branch `port-59-63`, not merged yet).

**Blocked by:** none (works on the `port-59-63` worktree, `/var/home/lcourant/Documents/Personal/projects/tor-port-59-63`)

**Status:** done (2026-12-08): approved by the user; committed 1f511a2 on port-59-63, merged into ticket-22-left-stick-pan

## Notes

- **Cause, as the porting agent found it.**
  - Ticket 63 keeps a thin backing panel in front of a game round where the round's fringe has see-through texels.
  - When it rounds a hidden corner, it also keeps the panels that stood behind the old square walls.
  - At HEAD, those panels sat on round 8's flat base. On the staircase, nothing is under them, so they hang alone.
- **How many.** 70 pieces on 10 of the 12 maps, by `analysis/ticket59/tools/orphans.py`. Example: `bg111_05` at 180°, cells 21,2, 18,25 and 1,18 (`analysis/ticket59/port/page05/`).
- **What not to do.**
  - Removing the panel where the round is see-through only brings the count to about 30.
  - It also opens the round's second fringe row to the sky. That is the `bg111_11` 8,1 fault the user rejected in ticket 59's round 4.
- **The user's rules from ticket 59** (2026-12-07):
  - No floating 2D panes.
  - No original tile removed: every game top, ledge and step stays drawn.
  - Painted tiles may go only with the surface they sat on.

## Findings (2026-12-08)

- **The real cause.**
  - `build_backs` (round 7's backings) lays a panel behind each open wall that has a face on its edge.
  - `r63_round_backs` runs after it. It removes walls in the hidden −x−z corners and in front of the game's arcs, but it leaves the backings that were laid for those walls.
  - On the flat base of round 8 those backings rested on the base. On the staircase nothing is under them, so they hang alone as square panes.
  - It is not about the see-through fringe, so removing panels there could never reach 0.
- **The rule (one general rule, no list of cells).** On staircase maps only (`c->stair`):
  - every backing laid by `build_backs` is tagged with its cell, side and row;
  - when `r63_round_backs` removes a wall, the backings tagged to that wall's cell, side and row go with it (`r70_take`);
  - `build_backs` then runs again for just those spots, after the rounds exist, so each new backing sits behind the round that now stands there (`build_backs_in(c, only, n)`);
  - where the old backing had nothing below it, the new one runs down to the face beneath, a piece per row (never past the bottom row, so the bottom fringe stays open as before);
  - a lid that `r63_round_backs` lays on a top with cut-out texels takes its texture from the nearest whole top, as `build_lids` already does for ledges (this closed a 31 px see-through spot at `bg111_07` 11,11, 135°).
  - Code: worktree `/var/home/lcourant/Documents/Personal/projects/tor-port-59-63`, `mod/src/hidden_sides.c`, +143 −2. It is uncommitted. A copy of the diff is at `analysis/ticket70/src.diff`.
- **Panes alone (`orphans.py`), 45° to 315°.**
  - At `5a055ad` there are 66 by my run; the porting agent counted 70. Per map: 01:2, 02:5, 04:4, 05:20, 06:6, 07:4, 08:6, 09:8, 11:4, 12:7.
  - With the fix, 0 are alone.
  - `orphans.py` still counts 27 pieces in the fix. They are the new backings, which touch the edge at the round's ends and sit behind the round. A ray outward from each meets a face within 0.15 (`analysis/ticket70/tools/orphans2.py`).
  - Checked by eye on `bg111_05`, `_12` and `_08` at 180°.
- **Checker (ticket 59's), 45° to 315° summed, `5a055ad` → fix.**
  - Through a wall: 2,885 → 2,882. No cell rose.
  - Bare faces:
    - the mod's: 11,447, unchanged;
    - the game's: 535,409 → 536,449, at `bg111_02` 6,10 and `bg111_07` 13,11. That is the round and the floor at its foot, which the panes covered before. It looks right by eye.
  - Open sides 5, tri1 2/27, see-into 37,286 and loose 1,058 are all unchanged.
  - Holes rose 840,823 → 845,179 and slits 18,063 → 18,796. This is sky past the island that the panes hid; ADR 0006 wants it.
- **Second fringe row.**
  - 784 rows were laid again, all 8 eighths backed above the bottom row.
  - Bottom rows: 104 backed (a neighbour spans them) and 2 open on the outline (`bg111_01` 19,2, `bg111_11` 6,0).
  - 0 second rows are open.
- **Other checks.**
  - Tops left out: 4 → 4.
  - 0°: pixel-identical on all 12.
  - The other 386 map files are byte-identical, with and without masks (`analysis/ticket70/census/census.txt`).
  - `meshes.py check`: identical output.
  - The sanitizer is clean on 44 runs.
  - `make dll` and the editor's build compile.
- **Preview page:** `analysis/ticket70/page/index.html`. Pictures, left `5a055ad`, right the fix:
  - `analysis/ticket70/page/1-bg111_05-180-18-14.jpg`
  - `analysis/ticket70/page/2-bg111_05-180-18-22.jpg`
  - `analysis/ticket70/page/3-bg111_12-180-5-3.jpg`
  - `analysis/ticket70/page/4-bg111_05-180-21-2.jpg`
- **Risks.**
  - Triangles rise: `bg111_05` goes from 54,335 to 68,340 (7.4 MB, under the 12 MB limit) and `bg111_12` from 40,199 to 45,349. Before ticket 59 these maps drew 92k and 101k.
  - The rule runs only on staircase maps, to keep every other map byte-identical. The same leftover backings likely exist on `bg111_13`, the `bg021` ruins and `bg022_01`, hidden there by the flat base. If one ever shows, it is a new ticket.
  - In extreme close-ups, sub-pixel seams show where a round meets a wall.
  - Some corner rounds show streaky texture now that no pane hides them. That is texture, the user's to paint.
- **Tools:** `analysis/ticket70/build.sh` and `analysis/ticket70/tools/` (`gen.sh`, `chk.sh`, `sum.py`, `orphans2.py`, `pair.py`, `census.sh`, `topaudit.py`).

## Acceptance

- [ ] `orphans.py` finds 0 such pieces on the 12 sky maps at 45° to 315°. Check its counting by eye on at least three maps.
- [ ] No new sky through a wall, no new face with nothing behind it, and no second fringe row open to the sky.
- [ ] Game tops left out: still only the 4 inside `bg111_08`'s tower.
- [ ] 0° unchanged. Every map file other than the 12 comes out byte for byte as in `5a055ad`.
- [ ] Edits files apply as in `5a055ad`.
- [ ] A short preview page, plain: what is tested at the top, at most 8 pictures (before/after pairs, worst first), the rest in tables.
- [ ] After the user accepts: committed on `port-59-63`. The merge waits for ticket 67, as agreed with the other session.

## Comments
- 2026-12-08, dispatcher: previews checked and published (https://claude.ai/artifact/Bf2DRfSWjnerSoFdPFrf9j).
- 2026-12-08, the user: "ticket 70 approved". Committed as 1f511a2 in the port worktree and merged; `mod/build.sh` builds. Step 15 of `docs/hidden-sides-build.md` describes it, and its line under Known limits is gone. No separate game run: the 59/63 run showed the one pane this removes, and offline the turned view of `bg111_05` grows to 7.4 MB of new faces, under the 12 MB limit.
