# 60: The editor's Base tool cuts the game's own sides and deepens columns

**What to build:** Ticket 48's Base tool (`make editor`, key U) gets two abilities for the sky maps:

1. **Cut the game's own sides, on turned views only.** Example: `bg111_07`'s waterfall, which hangs alone below the island when turned. 0° stays the game's.
2. **Deepen a column**, as well as cut it. Example: where the user wants ticket 55's deeper shape (`bg111_02` at 270°, `bg111_10` at 90°).

The mod draws exactly what the editor shows. [ADR 0006](../../../docs/adr/0006-sky-maps-floating-staircase-shaped-by-hand.md).

Decided by the user on 2026-12-07, in ticket 58's interview. No pink overlay: the user cuts live and sees the result.

**Blocked by:** 59

**Status:** done (2026-12-08): merged in 4526a03, tried by the user, in-game check passed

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

## Findings (2026-12-08, previews)

Offline only: the game was not run. Branch `ticket-60` (worktree `../tor-60`, commit `0c91515`, rebased on `7971ab2` with tickets 59, 63 and 70), not merged. Work files: `analysis/ticket60/` (`build.sh`, `tools/`, `census/`, `chk/`). Preview page: `analysis/ticket60/page/index.html`.

**What was there already.**
- Since ticket 59, a `base` cut on a sky map already cuts the game's own side on turned views. `r5_hide` leaves out the game's triangles below the new underside, and the new last row takes a fringe tile (`stair_fringe`). The ticket's note "never touches the game's own sides" was ticket 48's README. Of `bg111_10`'s 40 cuts, 23 already go through the game's side.
- 0° stays the game's: the turned view's hidden list doesn't apply there (0 px change in both examples).

**What was built.**
- **A new line, `foot X Z K`** (`HS_FOOT`), on the twelve sky maps only (elsewhere counted missed). The column under cell (X, Z) ends at step K:
  - above the starting shape it is a cut, as a `base` line, never above the least thickness under the top. It also sets `stair_cut`, so a game side whose row above the new foot is only half a tile gets the depth clamp's fix (`stair_full_foot`);
  - below it, the column is deepened (`r60_deepen`), never below the mesh's lowest point. The rest follows from the existing code: the game's rock points the block now stands behind are left out turned, and walls and front faces go down to the new underside with the crumbling tile on their last row.
- **Why a new line and not `base` below the underside:** a `base` line below the generator's underside changes nothing (ticket 48). Ticket 59 raised many undersides, so an old `base` line read as a foot could deepen a column the user never deepened. `bg111_10`'s 40 `base` lines keep their meaning, and the editor saves them as they were.
- **Code:** `r48_cuts` reads both kinds; a later line for a cell wins across them. Parser, formatter, `hs_base_cell.deep` (the depth limit, for the editor), `hstest -B`'s 8th column, `meshes.py` (`EDIT_RE`, merging by cell). Ticket 70's functions are untouched; the rebase on it was clean.
- **Editor (Base tool, U), on the sky maps:**
  - Ctrl+click a side or an underside: one step deeper.
  - Ctrl+click a top: down to the game's own side's foot (`own` in the base table).
  - Ctrl+drag: the same level over more cells; from a top, each cell to its own foot.
  - A plain click on a deepened block's side brings its foot back up; Shift+click gives back the starting shape. Undo and redo as before.
  - A light-blue aim box shows what is added; deepened blocks are outlined in light blue (G).
  - A cell keeps the kind of line it was read with until it is edited; then it is written as `foot`.
- `tools/editor/README.md` (Base tool, the edits file) and step 12 of `docs/hidden-sides-build.md` say how.

**Worked examples** (made in the editor by pointer events, saved into a copy: `analysis/ticket60/examples/`). The ticket's own example, `bg111_07`'s waterfall (7,9), is already cut by the depth clamp (ends at 11).
- Cut: `bg111_09` 17,5 from step 6 to 19 (`foot 17 5 19`, a click on its side at step 18), through the game's side and the floor at 6 the game shows at 0°. Round 3 of ticket 59 cut it to the same step. It changes 90° and 180°; at 270° it is hidden.
- Deepened: `bg111_10`'s x = 8 wall, 8 cells back to the game's own foot (`foot 8 2 -4` ... `foot 8 9 -3`), by Ctrl+drag along the tops at 180° and Ctrl+clicks at other angles. The saved file is the user's 46 lines unchanged, then the 8 `foot` lines.
- Pictures on the page: `page/1-bg111_10-deep-180.jpg`, `2-bg111_10-deep-90.jpg`, `3-bg111_10-deep-270.jpg`, `4-bg111_09-cut-90.jpg`, `5-bg111_09-cut-180.jpg`, `6-bg111_10-deep-90-close.jpg`.

**Checks.**
- Byte for byte: all 398 map files, with their cut-out masks and with none, with the user's edits as a fresh export gives them: 796 of 796 the same as `7971ab2` (`census/bytes.txt`).
- Ticket 59's checks on the examples (45° to 315°), before → after:
  - `bg111_09`: sky through a wall 4 → 4 px, the mod's bare faces 1,259 → 1,259 px, open sides 0 → 0, spikes 0 → 0;
  - `bg111_10`: sky through a wall 187 → 165, bare 3,121 → 2,304, open sides 5 → 5, the mod's spikes 4 → 4;
  - stilts rise on `bg111_10`, which is the deepened wall itself;
  - 0°: 0 px differ on both.
- Stress test (`tools/stress.sh`), the twelve maps with `foot` lines: every cell as deep as allowed, every cell as thin as allowed, and a random third with out-of-range and `base` lines mixed in.
  - ASan and UBSan are clean, and the sanitized build gives the same bytes.
  - Thinning opens no side.
  - Deepening leaves only one column of samples at a rounded corner's end, already open in the unedited map, now longer (checked on 4 maps). No face hangs below an underside.
  - Ticket 48's `sides.py` now also sees the game's rounded corners and walls set back in the cell (`RAY=1`, `SETBACK`).
- Editor: started on a test port (8766) from the worktree with a copy of the edits. 17 steps by real pointer events, all passed (`tools/ed60.py`); the server was stopped. `meshes.py check` with the new generator: `bg111_10`'s 1 tile and 40 cuts apply.
- `mod/edits/` is untouched in both trees.

**What remains.**
1. The user reviews the page.
2. Merge `ticket-60`, then one look in the game: `bg111_09` and `bg111_10` with the examples' lines, turned and at 0°.
3. Ticket 61: the user shapes the maps in `make editor`.

## Comments
- 2026-12-08, the user, after trying the tool in `make editor`: "everything else is good". The faults they found are in the generator, not the tool: ticket 75. They want the water column in their first screenshot to go down to the base map's level (`analysis/ticket61/user/1-water-column-down-green.png`). That is a deepen in the editor, which is theirs to do (ADR 0006).
- 2026-12-08, dispatcher: in-game check on `bg111_10` with the user's own file (40 `base` lines, 2 `foot` lines, 143 painted tiles): the game draws what the editor draws at 0° (the game's own picture), 90°, 135°, 180° and 270°. The water column 18,4 reaches the user's foot. 3.0 MB of new faces turned, no v0 fallback, build 1.4 s on the worker thread. A small water-coloured triangle shows on the slanted tile above the column at 90°, in the editor too. Page: `analysis/ticket60/game/page/`. Also: a Deepen button (J) added to the editor at the user's request.
