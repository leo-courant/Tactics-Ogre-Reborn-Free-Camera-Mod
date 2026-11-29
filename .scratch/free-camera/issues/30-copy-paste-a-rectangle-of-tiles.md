# 30: Copy a rectangle of tiles and paste it elsewhere, with a preview

**What to build:** In the paint editor (ticket 19), select a rectangle of tiles on a wall, copy it, and paste it onto new faces elsewhere. Before placing it, a preview shows where it would go and whether it fits. This makes repeating a feature quick, like a window with its gate across a castle's back.

Asked by the user on 2026-11-29: "add a feature where i can select a rectangle and copy paste or apply that texture somewhere with a preview or where it would fit. that way i can apply areas (windows with gates) across for make editor"

**Blocked by:** none

**Status:** done (2026-11-29), accepted by the user

## What was built (`tools/editor/editor.js`, `index.html`)

- **Select (S):** drag a rectangle on any wall: the map's own faces in any facing, or new faces. The drag follows the wall's plane, so it can run past the faces.
  - On release it is copied: a grid of tiles, columns left to right as seen from the front, rows bottom to top.
  - Each tile is the brush the eyedropper would take there: a map side tile, or what a new tile shows (painted or generated).
  - A tile the wall doesn't have stays empty. Partial tiles are counted in the status line, as the eyedropper warns.
  - The copy is drawn under the brush, a cell wide by a step tall per tile.
- **Paste (Ctrl+V):** the copy follows the pointer over the new faces, with the tile under the pointer taking its bottom-left tile.
  - Tiles that land on a new face show their texture and a green outline. Tiles that don't show a red outline and are skipped.
  - The preview's textures are the source triangles cut to each tile and mapped as the brush maps them (mirror, turns), so it shows what the generator will build, without its light.
  - Click places it as one undo step; Shift+click paints only unpainted tiles; M mirrors the copy; Esc stops.
  - Each pasted tile is an ordinary `side`, `top` or `rect` edit: the edits format and the mod are unchanged.
- The copy is kept for a variant with the same mesh and dropped on another map.

## Checks

Driven in headless Chromium on Almorica (`bg003_01_c0_t00`), with the server on a copy of `mod/edits/` (`serve.py --edits`), never the real folder:
- Selected the gate tower on the castle front (map faces `+x 3`, cells 7 to 9, steps 11 to 27): copied 3×17 tiles.
- Pasting on the castle back (new faces `-x 1`) at the same place: the preview said 50 fit and 1 has no new face. Placed: 50 edits, and the generator applied 50 of 50, missed 0.
- Moved up so the copy runs over the top of the wall: 37 fit, 14 red.
- Undo and redo take back and restore the 50. Mirrored and Shift+pasted beside it: 48 more.
- Copying from new faces works. Opening `_t20` (same mesh) kept the copy; opening Golyat dropped it.
- Nothing was saved.

Preview: https://claude.ai/artifact/JcCjCLSSM5dAkv4h19AZw1

## Not done

- Pasting onto the map's own faces: only new faces can be painted (ticket 19).
- Turning a copy by 90°: walls are a cell by a step per tile, so a turned copy doesn't line up.
- Copying tops (a rectangle of the ground): not asked.
