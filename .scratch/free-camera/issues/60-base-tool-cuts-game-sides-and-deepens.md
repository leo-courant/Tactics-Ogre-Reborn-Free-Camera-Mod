# 60: The editor's Base tool cuts the game's own sides and deepens columns

**What to build:** Ticket 48's Base tool (`make editor`, key U) gets two abilities for the sky maps:

1. **Cut the game's own sides, on turned views only.** Example: `bg111_07`'s waterfall, which hangs alone below the island when turned. 0° stays the game's.
2. **Deepen a column**, as well as cut it. Example: where the user wants ticket 55's deeper shape (`bg111_02` at 270°, `bg111_10` at 90°).

The mod draws exactly what the editor shows. [ADR 0006](../../../docs/adr/0006-sky-maps-floating-staircase-shaped-by-hand.md).

Decided by the user on 2026-12-07, in ticket 58's interview. No pink overlay: the user cuts live and sees the result.

**Blocked by:** 59

**Status:** ready-for-agent (2026-12-07)

## Notes

- **Today's tool.**
  - Click or drag cuts columns from the bottom; Shift+click gives a column back.
  - It never goes above the least thickness under a top, and never touches the game's own sides.
  - Cuts are saved as `base X Z K` lines in the user's edits file (`tools/editor/README.md`).
- **The game's own triangles.** The mod can already leave them out on turned views: the `hs_faces.hidden` list, ticket 34. A cut through a game side adds to that list, and whatever the cut opens gets closed with faces.
- **What a cut or deepened column ends in.** The same as everywhere on these maps (ticket 59): the crumbling tile at its new foot, with no face behind it.
- **The user's edits files.** Never delete, overwrite or rewrite them. New kinds of line go after the existing lines; files without them read and build exactly as before.

## Acceptance

- [ ] On a turned view the tool cuts a game side from the bottom up. At 0° the game's picture is unchanged.
- [ ] The tool deepens a column below the starting shape, and Shift+click still gives back the starting shape. Both have undo and redo.
- [ ] What a cut or deepening exposes is closed and paintable; the checks of ticket 59 still pass.
- [ ] The mod reads the new lines and draws the same as the editor: offline with `tools/hstest`, and once in the game.
- [ ] Maps without the new lines come out byte for byte as after ticket 59.
- [ ] `tools/editor/README.md` says how to use it.
- [ ] A worked example in a preview, not saved into `mod/edits/`: `bg111_07`'s water cut at 90°, 180° and 270°.

## Comments
