# 78: The fade's decision takes up to 5 ms on the sky maps

**What to build:** Check the frame rate on the slowest map, and if it drops, make the fade's per-frame decision faster without changing what it decides.

Found by ticket 74 (offline: `mod/src/fade.c` at `4526a03` built for Linux, one performance core of this PC, `analysis/ticket74/src/sweep.c`). The decision (which Pieces fade for the cursor and every unit, and which units are Figures) runs on every frame where the view, the cursor or a unit moves, so on every frame of a turn.

- Cursor and 24 units on random cells: 0.7 ms on average over all maps; over 2 ms on 27 maps; over 4 ms on 3, all sky maps at 180°: `bg111_06_c0_t00` 5.4 ms (with the one-layer list), `bg111_08_c0_t00` 4.2, `bg111_10_c0_t00` 4.2.
- 64 units (the most the mod tracks), slowest of 20 draws: up to 17.8 ms (`bg111_06_c0_t00` at 180°).
- On `bg111_06_c0_t00` at 180° one cell's `mark_hiders` (9 rays) takes 0.19 ms: the rays cross the sky map's Hidden Sides (24,464 new triangles against the game's 2,577).
- Tried, same decisions, no gain: the ray grid without the faces below the lowest top (the hanging base); stopping `mark_hiders`'s rays above the highest Piece face.

**Blocked by:** 73 (game lane, same file)

**Status:** done (2026-12-08): 60 fps in the game on the worst sky map (ticket 76), nothing to build

## Acceptance

- [ ] In the game: `bg111_06_c0_t00`, a battle with its full roster, turning through 180°: the fps and the mod's `ms_max` (fade switch, `tools/memscan/fade.py`).
- [ ] If it drops below 60: a faster ray test giving the same decisions on all 266 maps (ticket 74's sweep compares them), and 60 fps there.

## Comments

- 2026-12-08, from ticket 73 (in the game): the fade decision's slowest frame reached 11.3 ms once during a stick turn on the hillside town `bg000_50_c0_t00` (ticket 67 saw 2.4 ms there; Almorica 1.4 ms, the walled yard 1.6 ms). The frame rate stayed at 60. Same question as this ticket: measure it with the sky maps in the game before building anything.
- 2026-12-08, from ticket 76 (in the game, ticket 76's build): `bg111_06_c0_t00` swapped in for Almorica, Almorica's roster (12 units), sweeps 135° → 225° by 0.5° every 12 ms (about 41° a second) on the battle camera, `yaw.py`'s way (`analysis/ticket76/src/watch.py`). Three sweeps: 60.2, 60.0 and 59.9 fps. The decision took at most 1.58, 3.29 and 1.93 ms; `ms_max` 3.29 ms over the runs. At 180°, 6 to 7 Pieces fading, 1.26 to 1.76 ms on the frame the view reached it. At rest at 180°: 60.01 fps. No drop below 60 with this roster; the offline 5.4 ms (24 units) and 17.8 ms (64 units) need more units than this battle has. The sweeps ran during the guests' and enemies' turns, on the battle camera; sweeps that fell on a dialogue (camera slot 1, which the mod doesn't turn) were left out. Not measured: a real stick turn (Denam's turn wasn't reached).

- 2026-12-08, dispatcher: closed without building, as this ticket planned: in the game (ticket 76) `bg111_06_c0_t00` held 60 fps (59.9 to 60.2) turning 135° to 225°, the decision at most 3.29 ms. Reopen only if a real stick turn on a sky map drops below 60.
