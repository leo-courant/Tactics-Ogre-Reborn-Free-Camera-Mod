# 68: A long pan up leaves the map at 135° and 315°

**What to build:** At a resting diagonal, a long pan stops no further from the map than the stock game's does at 0°, as ticket 47 made it at 90°, 180° and 270°.

Found by ticket 64 (2026-12-07), checking ticket 47 at the diagonals now that the view rests at any angle.

**Blocked by:** none. Game lane: changes `mod/src/keep_view.c` and runs the game.

**Status:** ready-for-agent (2026-12-07), triaged by the user

## What was found

Almorica, save 001, Denam's turn: Reset Camera, Focus Active, the Yaw Offset set with `tools/memscan/yaw.py`, the left stick held 2.5 s. How far the middle of the screen's line of sight passes from the terrain, in world units (ticket 47's measure; stock at 0°: 5.76 for up, the largest of its four):

| Pan | 45° | 135° | 225° | 315° | 20° |
|---|---|---|---|---|---|
| up | 1.21 | **9.15** | 0.57 | **8.92** | 0.65 |
| down | 0.01 | 0.00 | 0.50 | 0.01 | 1.41 |
| left | 0.00 | 0.00 | 0.00 | 0.01 | 3.84 |
| right | 0.01 | 0.00 | 0.00 | 0.00 | 0.01 |

Numbers: `analysis/ticket64/pans.txt` (script `analysis/ticket64/panmeasure.py`, reading the camera from the running game). Pictures: `analysis/harness/t64-p-up-135.png` and `t64-p-up-315.png` show only backdrop; `t64-p-up-0.png` (stock) shows the castle's top in the corner.

## Why (reading, not traced)

The game's clamp keeps the middle of the screen inside the rectangle around the map on screen (ticket 47). The rectangle's top is the highest point of the map on screen: Almorica's castle top, 12.25 units up, which shows on screen as if it stood about 20 cells further back. At 0° the castle is the far corner, so the middle stops near it. At 135° and 315° the castle is the map's left or right side, so its top sets the rectangle's top at one side of the screen while the middle's line of sight runs on 9 units past the far edge.

## Open

A rule that keeps the middle near the map whatever stands at the screen's sides (for example the map's outline on screen instead of its rectangle) changes what a long pan shows at every angle, stock 0° aside. That is a design choice for the user.

## Comments

- 2026-12-07, the user said yes to the dispatcher's recommendation (Q18): a pan's limit follows the map's real outline on screen, not its rectangle, so a pan never leaves only backdrop, at every turned angle (90°, 180°, 270° included). Game lane: after 66.
