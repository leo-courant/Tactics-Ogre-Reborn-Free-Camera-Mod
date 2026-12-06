# 33: A tall slab stands under a cut-out board's cap

**What to build:** A prop modelled as a flat cut-out (a board traced by triangles, with a thin strip of top) gets new faces only inside its outline, not a slab filling the rectangle under its cap.

Found by the user on 2026-11-29 in the editor, on `bg214_01_c0_t00` (Coritanis Castle's execution ground), marked with holes: "there is a weird upwardly stretched 2d structure near the lake on the stone block".

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## Cause

- The gallows on the stone block (x 6.8 to 7, z 5 to 6) is two boards, a +x face at x = 7 and a +z face at z = 6, their triangles tracing the gallows' outline from step 6 up to 6.94. A strip of top 0.16 wide caps them.
- The generator built −x walls under the strip down to the block. Pieces outside the board's outline have no face behind them and, since ticket 29, take a borrowed tile, so the wall filled the whole rectangle: a tall pale slab seen from every turned view.

## Fix

- `thin_board` in `mod/src/hidden_sides.c`: a piece with no source is dropped when a +a face stands within 0.3 beyond its plane and the top 0.3 past the plane is below the piece.
- That alone left one board of the gallows showing from behind (user, 2026-11-29: "they don't look like gallows at all... only 1 face of the gallows is rendered"). `build_boards`: every +a triangle with no solid behind it is drawn again facing −a, in place, so a cut-out shows from every side. 50 map files, 2,968 triangles; the editor can't paint them (kind 0).
- `docs/hidden-sides-build.md` step 6. Checks are in ticket 27 (same run).

## Comments

- Preview (2026-11-29): https://claude.ai/artifact/9CocQx6ALjhG6QwRjmuW2r

- 2026-12-06, the user, on the same preview (the gallows, `bg214_01_c0_t00`): "the gallows are not good. They still look like it's missing a lot of textures or something."
- 2026-12-06, the user, a little later: "the gallows look messed up even in the before screenshot."
  - Dispatcher's reading: the fault may not come from this ticket's change, or from the Hidden Sides at all. Check first how the gallows look in the stock game's own mesh and in the preview's renderer (cut-out textures, transparency) before changing the generator.

- 2026-12-06, review round 2: the user was right, and the fault is in the pictures, not in the generator. No mod code changed. New preview: https://claude.ai/artifact/55bm61S8kPFgH5Kg5FVuwy
  - **Finding: the "gallows" is a guillotine that exists only in a painted picture.**
    - `bg214_01`'s file holds a picture of the whole scene in the Default View (`bg214_01_p00`, 2048×2048, in the mesh section). It shows a wooden guillotine on a wooden platform. 39 files have such a picture: the 38 `bg2xx` story-room files and `bg009_03`. No other map file does.
    - The game draws the picture, not the atlas. Seen in the game on another of these rooms: ticket 05's capture of Golyat's ruined house (`analysis/harness/m1-yaw000.png`) is `bg206_01`'s picture, while that mesh with the atlas is a checkerboard.
    - The mesh under the picture is a stand-in. Drawn from the Default View, `bg214_01`'s mesh lies exactly on its picture: the guillotine's frame is the flat +x board, its rope the +z triangle, the platform the stone block. Their UVs point into a tower wall of the atlas: the grey and teal slab.
    - The editor and `tools/hstest/render.c` draw the atlas. So the user's fault in the editor, both earlier previews and their "before" pictures all showed this map with the wrong texture.
  - **What it means for this ticket:**
    - The mod never turns the view on these rooms: it turns camera slots 0 and 3, and story scenes use slot 1 (ticket 07). In the game the guillotine is only seen from the front, as the painting.
    - The ticket's change stays. Of the 2,968 triangles drawn from both sides, 2,334 are on 12 of the painted story-room files, where nothing shows them; 634 are on 38 other map files (the town maps' railings and thin props).
    - With the picture laid over the mesh, today's generator shows the guillotine's frame from behind as a flat cut-out; the generator before this ticket's commit showed only the rope's triangle.
    - The generator at the commit before this ticket's (`d60bf90^`) builds no full slab at the guillotine, only slivers at x = 6.91; the slab the ticket describes was not reproduced from a commit.
  - **Docs:** `docs/battle-maps.md` ("Painted story rooms"), `docs/hidden-sides-build.md` (Known limits). The editor showing these 39 files wrongly is ticket 39, for the user to decide.
  - **Pictures** (`analysis/ticket33/`, gitignored; `index.html` there is the preview page):
    - `house-game.jpg` (the game), `house-picture.jpg` (`bg206_01`'s picture), `house-mesh.jpg` (its mesh with the atlas);
    - `guillotine-0-picture.jpg`, `guillotine-0-mesh.jpg`, `guillotine-0-overlay.jpg` (Default View: the picture, the mesh with the atlas, both half and half);
    - `guillotine-270-before-pic.jpg`, `guillotine-270-now-pic.jpg` (Yaw 270, the picture laid over the map's own faces), `guillotine-270-before-atlas.jpg`, `guillotine-270-now-atlas.jpg` (the same with the atlas). Sky in yellow.
    - Tools there: `render_pic.c` (a copy of `tools/hstest/render.c` that can lay a picture over the mesh), `shot.sh`, `p00.py` (decodes a file's picture), `fit.py` (finds where the mesh lies on the picture), `census.py` and `picture-maps.txt` (the 39 files), `boards.py` (board triangles per file).
  - **Checks:**
    - `bg214_01`'s mesh, drawn at 64·√2 pixels per unit, was matched to its picture by correlation: one clear peak, at a whole offset (64, 788). With the picture laid over the mesh, Yaw 0 gives the picture back.
    - All 398 dumps were built with today's generator to count board triangles: 50 files, 2,968, as the ticket says.
    - `mod/edits/` not touched.
  - **Not seen in the game** (the Steam client was not running), and what the pictures can't tell:
    - `bg214_01` itself in the game. That it shows its picture is inferred from `bg206_01` and the file's layout.
    - That the view can't be turned there: from ticket 07's camera slots, not tried on a story room with today's mod.
    - How the game lays the picture on the mesh. The Yaw 270 pictures are a reconstruction, and their new walls keep the atlas.
- 2026-12-06, the user, on the round 2 finding: "yes if it is a story room, which i wouldnt know, then no need to render the map in all directions and we ensure that it is properly rendered when it is time". Accepted; the story rooms are ticket 39.
