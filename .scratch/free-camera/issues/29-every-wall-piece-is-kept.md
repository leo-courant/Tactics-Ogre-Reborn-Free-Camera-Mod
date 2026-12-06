# 29: Every wall piece is kept, so the back of a map has no slots

**What to build:** The generator builds every new wall piece, including ones with no face of the map behind them, on every map. The back walls then have no slots open to the sky.

Asked by the user on 2026-11-28 in the editor, on `bg014_0B_c2_t00`: "can we re-evaluate the logic for gaps in the maps? lots of them have these gaps on the sides". On seeing a prototype the user chose to keep every piece, and asked for it on all maps, not just the ones shown.

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user on the previews

## Cause

- Rule 6 of `docs/hidden-sides-build.md` dropped a piece with no +a face behind it, unless a piece below it in the same stretch had a source.
- Wherever the far side of the map ends higher than the near side, whole columns were dropped. You looked under the floor to the sky.
- The rule was meant to stop the void floor of interior maps (`bg112_01`) growing skirts.

## Fix

`emit_piece` in `mod/src/hidden_sides.c`: a piece with no source always borrows a tile (`matching_side`, else `nearest_side`), as pieces above a sourced one already did. `emit_span` no longer tracks whether a piece below had a source.

## Checks

All 394 map files from the game folder. 55 of them had not been decoded by the editor yet, so they were dumped for this.
- Before (the last commit plus ticket 25) against after:
  - 266 files are byte for byte the same. 128 change, including 5 of the 55.
  - Pieces go from 376,858 to 397,277.
- Seen from behind (level rays along +x and +z, where the new walls face): the see-through area falls from 400,100 to 23,758 samples. 85 files are better and none worse; `bg014_0B` goes from 7,240 to 0.
- The ASan/UBSan build runs clean on all 394. The slowest build is 47 ms (`bg000_52`).
- Rendered at Yaw 180 (prototype, same rule): `bg014_0B`, `bg111_05` and `bg021_04` are closed blocks; `bg112_01` gains a thin edge under its black floor; `bg022_01`'s floating islands become long columns.
  - Preview: https://claude.ai/artifact/FUuHTjKKczPZLtHQ7pwoPo
- All 21 of the user's saved maps apply with 0 missed, before and after (copies; the files weren't touched).
- Not seen in the game.

## Left

- Seen from the front, the new walls now reach below the map's own front edges, so a camera turned to look under the front edge sees the back of a new wall. The stock game looks under that edge too.
- Ragged edges (`bg214_01`, `bg215_01`) and ticket 27 (hip roofs) are other causes.

## Comments

- 2026-12-06, the user: "29 is good, all the afters in the previews are good, i would still need to check myself." Accepted on the previews; the user will still look in the game themselves, and a fault found there comes back as a new comment.
