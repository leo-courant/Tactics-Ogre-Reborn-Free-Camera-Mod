# 75: A hole beside a round on bg111_09, and uneven feet on bg111_01

**What to build:** Two faults the user found in the editor on 2026-12-08 (ticket 61), at HEAD `4526a03`, with no edits on either map:

1. **`bg111_09_c0_t00`: a missing texture.** In the middle of the map, where a wall meets the foot of a rounded tower, there is a hole with sky behind it (green circle in `analysis/ticket61/user/2-bg111_09-missing-texture-green.png`). It is likely from tickets 63 and 70, the round backs and the backings laid again behind them.
2. **`bg111_01_c0_t00`: uneven texture at the end of a column.** At the two green arrows in `analysis/ticket61/user/3-bg111_01-uneven-ends-green.png`, a block's bottom ends unevenly on one side. The user, verbatim: "uneven texture on one end, where we probably have to extend by one down on the side". So the side face at the end of the row should reach one step lower, level with the block's foot.

Find the cells, find the cause, and fix both with general rules (ADR 0006: no per-map list). Look for other spots of the same kind on the 12 sky maps.

**Blocked by:** none

**Status:** ready-for-agent (2026-12-08)

## The user's rules (tickets 59 and 70)

- No floating 2D panes.
- Every game top, ledge and step stays drawn.
- Painted tiles may go only with the surface they sat on.
- Only the bottom row of rock points at a foot is open.
- 0° stays the game's.

## Acceptance

- [ ] Both spots closed, at every angle that shows them.
- [ ] The same kind of fault counted on the 12 sky maps before and after; 0 after, or the rest explained.
- [ ] Ticket 59's checks do not get worse. The tops audit stays at 4.
- [ ] Every other map file is byte-identical to `4526a03`, with and without masks.
- [ ] `foot` lines and the user's edits files apply as at `4526a03`.
- [ ] A short preview page: at most 8 pictures, before/after, worst first.
- [ ] Merged only after the user accepts, and after asking the other session if a game-lane ticket of theirs is running.

## Comments
