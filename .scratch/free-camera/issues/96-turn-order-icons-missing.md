# 96: The turn order's unit icons go missing

**What to fix:** The bar at the bottom of the battle screen shows the turn order: one small unit sprite per unit, the active one in a yellow glow. In both of the user's screenshots of 2026-12-08 (Golyat at 188°, `20261208182939_1.jpg`; the Gates of Almorica at 90°, `20261208191617_1.jpg`) the bar shows only the glow: no unit sprites at all.

It comes and goes. The harness's captures show the same since 2026-11-27 (ticket 12's first Hidden Sides session, `t12-g1.png`): about 1 capture in 8 has the bar empty, in runs within one session (`t37l-old-dpad-1panned.png` has the icons, `t37l-old-dpad-2dpad.png` a moment later doesn't), at every angle, 0° included (`t07-ring.png`), with the command ring open or not. No capture of the stock game shows the bar to compare. So it isn't known yet whether the mod causes it or the game hides the bar by itself in some state.

Reported by the user, 2026-12-08 ("character turn order missing, only glow left").

**Blocked by:** none

**Status:** ready-for-human (2026-12-10): awaiting the user's review

## What to do

1. In the game, get the bar empty, then switch the mod's parts off one at a time (fade, Hidden Sides, unit facing, map objects) to find the part that empties it; and check whether the stock game ever empties it the same way.
2. Fix the cause.

## Acceptance

- [x] The turn order's icons show at every angle and through a whole player turn (cursor moves, pans, turns, command ring). Checked on Golyat, Denam's turn 1, up to choosing a destination; no unit was moved and no enemy turn was played.
- [ ] Nothing else changes. Checked on Golyat only: units face the same way at 90, 180 and 270 degrees with and without the fix.

## Comments

- 2026-12-08: not reproduced. On Golyat (New Game) over about 70 captures the icons stayed: fade and Hidden Sides switched on and off, every turned angle, zoom, LB/RB through all units, cursor moves, the command ring and Move, back at 0°. A load of test save 001 to try Almorica was stopped at the world map, so as not to risk the autosave (the user: "do not override my saves").
- What the old captures show (by eye; the earlier pixel scan was wrong): once the icons go they stay gone for the rest of the session, at every angle, 0° included. The bar was fine in every capture up to ticket 15 (2026-11-27 23:49) and empty from the ticket 07 session on (23:59, Almorica from save 001, yaw.c only changed). In ticket 21's session they vanished on the frame the whole 3D scene failed to draw (sky only, `t21-180e.png`), so the icons belong to the 3D sprite pass. In ticket 66's they went when the cursor first hovered Lanselot (11/15, `t66-move1.png`). Checked and ruled out: View build takes only rcx and rdx (so the yaw hook clobbers no argument); placement.c only acts on a turned view.
- Next: the user's steps (map, what was done just before). Reaching Almorica's battle from save 001 again needs the user's OK first: entering a battle may write the autosave.
- 2026-12-10: reproduced, and fixed in `mod/src/facing.c`.
  - **Cause: the mod.** To turn the units with the view, it permutes each sprite file's table of pictures by direction. Some animations have pictures for directions 0 and 1 only, and the bar's icons use one of those. At 180 degrees the permuted table told the icons "no picture". The icons read the table only when the bar is rebuilt, so they went at the next step through the units rather than at the turn itself, and stayed gone, at 0 degrees too. That is why it looked random.
  - **Fix.** An animation that lacks a direction keeps its table as the game loaded it.
  - **Without the fix** (0.9.0 as on `release-0.9.0`): New Game to Golyat, free cursor, T twice to 180 degrees, E (next unit): the bar is empty but for the glow. It stayed empty at 270 degrees and back at 0.
  - **With the fix**, the same steps and more, 31 captures, all 16 icons in every one: 90, 180, 270 and back at 0 degrees, arrow-key pans and Q/E at each; at 90 also cursor moves, E through to the ninth unit and back, the command ring, Move; during and after a Free Turn, and after Reset Camera.
  - Not checked: the Gates of Almorica (it needs a save), enemy turns, a unit's action.
  - `tools/harness/golyat.sh` (New Game to Denam's first turn, no save written) now drives by keyboard, since the game ignored the harness's pad again, and knows the title by its logo: the first version took a frame of the intro movie for the title menu.
