# 26: A wall tile cut short by a chimney in front of the wall behind it

**What to build:** A new wall tile whose far side is only partly a face (a chimney, a dormer) is built whole: the rest takes the next face further back, or a whole tile when there is none.

Found by the user on 2026-11-28 in the editor, on `bg000_05_c0_t00` (30×30): a hole at the top of a house's wall at the map's −x edge, open to the sky with a post standing in it.

**Blocked by:** none

**Status:** done (2026-11-28), awaiting the user's review

## Cause

- Each new piece takes its texture from the nearest +a face behind its centre, and is cut along that face's triangles (steps 5 and 7 of `docs/hidden-sides-build.md`).
- At x = 0, cell z 17, step 16 on `bg000_05`, that face is a chimney's front at x = 2.375. It covers only part of the tile, and the rest of the tile was dropped. The "post" was the part the chimney covered.
- Behind part of the rest there is no side face at all: the house's back wall (x = 3) is a gable that slopes away below that height.

## Fix

In `mod/src/hidden_sides.c` (`emit_from`, `subtract`, `fill_rest`):
- After a piece is emitted from its source plane, the parts it covered are subtracted from the piece.
- Each leftover takes the next face further back at its own centre, up to 3 planes deep.
- With nothing behind, it is laid over a whole tile chosen as for a piece with no source (`matching_side`, else `nearest_side`).
- Pieces laid over another tile (misfits, earth) are not changed.

## Checks

- **See-through holes** (level rays along ±x and ±z that pass behind some face but meet none turned towards them), base (the last commit plus ticket 25) against this fix, on the 339 cached map files:
  - 271 files are byte for byte the same, 68 change.
  - In total, hole area falls from 363,055 to 175,852 samples. The town maps gain the most: `bg000_52` 18,120 to 1,013, `bg300_53` 16,264 to 1,283, `bg000_0C` 13,130 to 895.
  - `bg000_05`: the hole is closed. Two 6-sample slivers remain outside the map's corner.
  - 15 files score worse. These are floating maps (`bg022_01`, `bg021_05`, `bg111_*`, `bg120_05`): their hanging columns were cut into diagonal slivers and are now whole, and the longer columns are counted from behind. Rendered at Yaw 180, `bg022_01` looks tidier.
- **The user's saved maps** (copies of all 7 files in `mod/edits/`) apply with 0 missed. `bg000_02` applies 207 of 207, where 206 applied before: a painted tile sat on a hole.
- Build time over the 339 files is 4.8 s, against 4.7 s before; the slowest is 49 ms.
- The ASan/UBSan build is clean on 7 maps, and the DLL builds.
- Not seen in the game.

## Related

- Ticket 27: a house's back left open under a hip roof (`bg000_07`), a separate cause.
- Ticket 28: floating maps' hanging walls have gaps (`bg021_04`).
