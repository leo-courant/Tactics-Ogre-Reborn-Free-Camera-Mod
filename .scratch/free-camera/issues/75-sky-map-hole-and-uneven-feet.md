# 75: A hole beside a round on bg111_09, and uneven feet on bg111_01

**What to build:** Two faults the user found in the editor on 2026-12-08 (ticket 61), at HEAD `4526a03`, with no edits on either map:

1. **`bg111_09_c0_t00`: a missing texture.** In the middle of the map, where a wall meets the foot of a rounded tower, there is a hole with sky behind it (green circle in `analysis/ticket61/user/2-bg111_09-missing-texture-green.png`). It is likely from tickets 63 and 70, the round backs and the backings laid again behind them.
2. **`bg111_01_c0_t00`: uneven texture at the end of a column.** At the two green arrows in `analysis/ticket61/user/3-bg111_01-uneven-ends-green.png`, a block's bottom ends unevenly on one side. The user, verbatim: "uneven texture on one end, where we probably have to extend by one down on the side". So the side face at the end of the row should reach one step lower, level with the block's foot.

Find the cells, find the cause, and fix both with general rules (ADR 0006: no per-map list). Look for other spots of the same kind on the 12 sky maps.

**Blocked by:** none

**Status:** done (2026-12-08): merged as 52c64c1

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

## Findings (2026-12-08)

- **Fault 1, `bg111_09_c0_t00` 9,14 at 270°: a column held its cliff on +x and +z only.**
  - `r5_bottoms`' Attached pass brought a column down to the lower top in front of it only on its +x and +z edges, where the game draws a side of its own.
  - On −x and −z only the new walls close the drop. 9,14 ended at 9, one step above the top of 8,14 (8), which left a slot of sky between that top and the foot.
  - **Rule:** on the twelve sky maps (`c->stair`), a column also holds the cliff on −x and −z, down to the lower top. The pillar rule (`stair_shave`) never ends a column above a cliff it holds either.
  - The same rule closes `bg111_03_c0_t00` 5,24 (foot 25 → 23) and `bg111_08_c0_t00` 7,16 (12 → 10), pillars that stopped two steps above the block below.
  - Only those three cells change. The other nine sky maps, and 395 of the 398 map files with and without masks, build byte for byte as before.
- **Fault 2, `bg111_01_c0_t00` uneven ends: the editor, not the generator.**
  - `bg111_01_c0_t00` is the only map of the 398 whose UVs go past 1: 479 of its 3,446 triangles, u up to 1.91.
  - The game repeats the atlas there. The editor's texture was clamped, so those tiles read the atlas's see-through edge and vanished in rows. That is the step at each green arrow, and the holes at 0°.
  - The generator's output and ticket 59's checker (which wraps) were already even.
  - **Fix:** the editor's atlas texture is `RepeatWrapping`, and the swatch and the hover texel wrap too. `tools/mapview/check.c` wraps as ticket 59's checker does.
- **The same kind of fault on the 12 sky maps** (`analysis/ticket75/tools/slots.c`, with edits). Open slots between a lower top and a foot went 18 → 14.
  - The 14 left are all on +x or +z sides, where the game's own side ends above the lower top. All of them are open from the 0° camera too, so this is the game's own shape:
    - `bg111_06_c0_t00` 7,12;
    - `bg111_07_c0_t00` 9,9 to 9,12;
    - `bg111_08_c0_t00` 4,20;
    - `bg111_10_c0_t00` 10,8, 15,6, 16,8 and 21,5;
    - `bg111_11_c0_t00` 7,9, 7,10 and 7,12 (+x and +z).
  - The Base tool's deepen closes any of them by hand.
- **Checks against `10790b3`** (`10790b3` builds the same as `4526a03`: no generator, editor or mapview changes between them):
  - **Ticket 59's checker:**
    - through: 2,882 → 2,881;
    - bare, open sides and spikes: unchanged;
    - see-into: 37,286 → 35,686;
    - holes: +18,071. This is `bg111_08_c0_t00` at 45°: the same sky beside the longer 7,16 column, which the column now walls in on the screen.
    - through at 0°: 135 → 336. This is `bg111_03_c0_t00` 5,24, where the checker's solid now reaches 2 steps lower. The plain 0° render is pixel-identical on all 12 maps.
  - **Tops audit:** 4 → 4.
  - **Panes** (`orphans2.py` against round 4): 0 → 0.
  - **Edits:** `foot` lines (ticket 60's examples, and the user's `bg111_10_c0_t00` as saved today) apply as at HEAD. `bg111_10_c0_t00`'s edits give byte-identical output.
  - **Sanitizers:** clean.
  - **Builds:** `make dll`, the generator with `-Werror` and `check.c` all build.
  - **`meshes.py check`:** every edits file applies. Its one problem is pre-existing and unrelated: `bg003_01_c0_t00.txt` names a mesh no map file has.
- **Left for a new ticket:** the generator reads cut-out alpha with clamped UVs (`cut_texel` and others). On `bg111_01_c0_t00`'s 479 triangles past 1 that reads the wrong texels, though the output is even.
- **Branch:** `ticket-75` (f1015e0), worktree `../tor-75`. Steps 12 of `docs/hidden-sides-build.md` and `tools/editor/README.md` describe it.
- **Preview:** `analysis/ticket75/page/index.html` has 8 before/after editor pictures and the tables. Tools are in `analysis/ticket75/tools/` and `build.sh`.

## Comments
- 2026-12-08, dispatcher: previews checked and published (https://claude.ai/artifact/JqWESPskq1qzQ9G2eGgVht).
- 2026-12-08, the user: "ticket 75 approved".
- 2026-12-08, dispatcher: merged as 52c64c1 with the other session's go-ahead. No game run: only `bg111_03`, `_08` and `_09` change, 3 cells, offline-checked.
