# 96: The turn order's unit icons go missing

**What to fix:** The bar at the bottom of the battle screen shows the turn order: one small unit sprite per unit, the active one in a yellow glow. In both of the user's screenshots of 2026-12-08 (Golyat at 188°, `20261208182939_1.jpg`; the Gates of Almorica at 90°, `20261208191617_1.jpg`) the bar shows only the glow: no unit sprites at all.

It comes and goes. The harness's captures show the same since 2026-11-27 (ticket 12's first Hidden Sides session, `t12-g1.png`): about 1 capture in 8 has the bar empty, in runs within one session (`t37l-old-dpad-1panned.png` has the icons, `t37l-old-dpad-2dpad.png` a moment later doesn't), at every angle, 0° included (`t07-ring.png`), with the command ring open or not. No capture of the stock game shows the bar to compare. So it isn't known yet whether the mod causes it or the game hides the bar by itself in some state.

Reported by the user, 2026-12-08 ("character turn order missing, only glow left").

**Blocked by:** none

**Status:** in progress (2026-12-08): this session

## What to do

1. In the game, get the bar empty, then switch the mod's parts off one at a time (fade, Hidden Sides, unit facing, map objects) to find the part that empties it; and check whether the stock game ever empties it the same way.
2. Fix the cause.

## Acceptance

- [ ] The turn order's icons show at every angle and through a whole player turn (cursor moves, pans, turns, command ring).
- [ ] Nothing else changes.

## Comments
