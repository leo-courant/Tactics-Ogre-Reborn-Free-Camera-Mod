# 70: On the sky maps, rounded corners leave square panes hanging

**What to build:** On `bg111_01` to `bg111_12`, seen turned, no square piece hangs alone under or beside a rounded corner. The rounds of ticket 63 and the floating staircase of ticket 59 close together the way each closes alone.

Found on 2026-12-08 by the agent porting tickets 59 and 63 (commit `5a055ad`, branch `port-59-63`, not merged yet).

**Blocked by:** none (works on the `port-59-63` worktree, `/var/home/lcourant/Documents/Personal/projects/tor-port-59-63`)

**Status:** ready-for-agent (2026-12-08)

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

## Acceptance

- [ ] `orphans.py` finds 0 such pieces on the 12 sky maps at 45° to 315°. Check its counting by eye on at least three maps.
- [ ] No new sky through a wall, no new face with nothing behind it, and no second fringe row open to the sky.
- [ ] Game tops left out: still only the 4 inside `bg111_08`'s tower.
- [ ] 0° unchanged. Every map file other than the 12 comes out byte for byte as in `5a055ad`.
- [ ] Edits files apply as in `5a055ad`.
- [ ] A short preview page, plain: what is tested at the top, at most 8 pictures (before/after pairs, worst first), the rest in tables.
- [ ] After the user accepts: committed on `port-59-63`. The merge waits for ticket 67, as agreed with the other session.

## Comments
