# 19: Hidden Sides paint editor

**What to build:** An editor in which the user finishes every map's Hidden Sides by hand. It opens a map with the faces the rules generate (tickets 13, 14, 16) as the starting point. The user turns it in 3D and paints tiles onto the new faces with a brush, picking each tile from the map's own textures. Each map's edits are saved as a small table that the mod applies on top of the rules at runtime.

Decided by the user on 2026-11-28, reviewing ticket 14: "you will definitely not get 100% of the maps 100% correct. i think i have to use an editor to do all the maps myself, it will be faster and give a better result long term … happy to use what we have made as a base, and then i just iron out the details, like a paintbrush where i paint or apply the textures onto faces."

Before that (same day, during ticket 14) the user asked: "would it be better to have an editor for 3D? instead of guessing stuff we just build it?" The first answer was a narrow override tool beside the rules. The user's review turned it into the main way maps get finished.

**Blocked by:** none

**Status:** done (2026-11-28): slices 1 to 5 merged into master at the user's request. The painting itself is the user's (`make editor`).

## Decisions (user, 2026-11-28)

- **Palette: any atlas patch.** Eyedropper any visible face, or pick from the map's whole texture sheet, tops included (grass, water, stone). Saved as coordinates into the game's own texture, never pixels.
- **Brush: tile brush plus fill.** Click or drag paints one tile (one cell by one height step); fill paints a whole wall or the rest of a face.
- **Runs as a local web page.** A small local script reads the game files and serves a browser page (three.js). Game textures never leave the machine.
- **Variants share edits when their meshes match.** Paint once; a variant with an identical mesh gets the same edits, one that differs gets its own.

- **Tile pane, like Aseprite's tileset panel** (user, slice 2). Tiles have no names to type, so the editor lists every whole tile of the map (sides and tops, one per distinct texture, most used first) as pictures. Click one to paint with it. The eyedropper and the atlas picker stay.
- **Fill repeats the chosen tile over the wall** (the tiles of one plane joined by an edge; Shift: only the unpainted ones). A picked tile keeps the look it had where it was picked (not mirrored), whichever wall it goes on.
- **Explicit save** (Ctrl+S). Unsaved changes are marked, and leaving a map or the page with unsaved changes asks first.
- **Partial tiles:** the tile pane offers only whole tiles (one cell by one step). The eyedropper still takes a partial one, with a warning that painted tiles may show gaps.
- **Only new faces are painted**, never the map's own.
- **The atlas picker** drags a free rectangle, snapped to whole texels.
- **A clear map list with pictures** (user, slice 2): a browser of every map with a picture of it in the Default View, its file name and whether it has saved edits. It replaces paging with ◀ ▶ (those stay as shortcuts). This brings slice 4's map list forward.

Still open: geometry edits (later, if ever) and a brightness control.

## Constraints

- **The mod ships no game data or texture** (ADR 0001, 0003). An edit names *which* of the game's own texture patches a face shows: a stock tile of the same map, or a UV rectangle in the map's atlas. Those are coordinates, the mod's own data, which ADR 0003 allows ("a small per-map table in the mod names the source faces"). The brush paints game tiles, never pixels.
- **The editor reads the user's own game files** (`Data/bg/*.dat`, decrypted by `tools/mapfile`). Decoded meshes and atlases stay local, never in git or a published page.
- **The mod sees only the loaded mesh**, not a file name. Ticket 13 tells meshes apart by vertex count and a hash of 64 sampled positions; a table can be keyed the same way, checked offline against all 398 files for clashes.

## What exists to build on

- `mod/src/hidden_sides.c`: the generator, platform-neutral, already run natively by `tools/hstest`. The editor can run the same code (native, or compiled to WebAssembly with Zig) so the starting point is exactly what the game shows.
- `tools/mapfile/bgmap.py dump` (mesh), `tools/hstest/atlas.py` (atlas, BC7 via Pillow), `tools/hstest/render.c` (software renderer with the game's culling, PICK of triangle and UV).
- The generator's pieces are one cell by one height step on grid maps: a natural unit for a brush.

## Design questions (answered above unless noted)

- **Brush unit:** one tile (one cell by one height step) per click, with drag to paint a stretch? Plus fill a whole wall?
- **Palette:** only the stock side tiles of the same map (pick one with an eyedropper from any visible face), or any patch of the atlas (tops too: grass, water)?
- **Where it runs:** a local web page (three.js) served by a small local script that reads the game files, or a native window?
- **Variants:** the 398 files include variants of one map (`_t00`, `_t10`, `_t20`). Share one set of edits across them when the meshes match?
- **Scope beyond paint:** only textures, or also geometry later (Golyat's house backs are a roof running down to the map edge)?
- **Light:** painted faces keep the near light of ticket 16, or can the user adjust brightness?

## Slices (plan, 2026-11-28)

Each slice ends with something the user can try.
1. **View.** A local script decodes a map (mesh and atlas via `tools/mapfile`) and runs the generator; a three.js page shows the map with its Hidden Sides, textured, turnable, with the game's culling.
2. **Paint.** Eyedropper on any face, or a pick from the atlas; tile brush with drag; fill for a wall; undo; save the map's edits as a small text file in the repo (coordinates only).
3. **In the game.** The mod applies the saved edits on top of the generator when it builds that map's faces. Checked at Almorica, before/after.
4. **Every map.** A map list with a done/not-done mark per map (replaces ticket 20); variants with identical meshes share edits.
5. **Shipping.** The edits go into the release (compiled into the DLL or a data file next to it); `tools/package.sh` and its checks updated (ticket 11).

## Keeping edits valid

- An edit is keyed by where the tile sits (plane, cell, height step) and the map's mesh hash, not by the generator's piece numbers. Later changes to the generator then don't scramble the user's work.
- The generator stays the starting point but gets no more per-map tuning (decided 2026-11-28). The offline renderer in `tools/hstest` is kept as is; the editor replaces it for looking at maps.

## Related

- Ticket 20 (contact sheet) is folded into slice 4.
- Ticket 21 (brazier glow through walls) is a draw problem the editor can't fix.
- Ticket 18 (map objects) is about sprites, not the map mesh; if box-like objects become real geometry, placing them by hand could become an editor feature later.

## Comments

### Slice 1: View (2026-11-28, awaiting the user's review)

- `tools/editor/run.sh` starts `tools/editor/serve.py` on `http://127.0.0.1:8765/` (this machine only). The first run makes a venv with Pillow in `analysis/editor/venv`.
- The server lists the 394 battle maps (`bg_common.dat` is left out). It decodes a map with `tools/mapfile`, decodes its atlas (BC7, the same format on all 394 maps), and runs the generator through `tools/hstest`, built without sanitisers into `analysis/editor/hstest`. Everything decoded is cached in `analysis/editor/cache/` (gitignored).
- Page (`index.html`, `editor.js`, three.js 0.170 from jsDelivr):
  - The camera is orthographic like the game's, with a perspective toggle (P), Yaw buttons for the game's angle at each Quarter Angle, and Q/E quarter turns.
  - Toggles: Hidden Sides (H), mark new faces (T), game culling from the map's own winding (C), nearest texels (N). The "Rules" menu switches between today's generator, t16, t13 and farlight.
  - Shader: texel × vertex colour / 128, as `render.c`. A side-by-side check with `render.c` at Yaw 180 on Almorica showed the same faces and tiles.
  - Hover outlines the triangle and shows map or new face, its facing, plane, cell, height step and UV: the key slice 2 will store edits under.
- Not handled: atlas alpha (about 20% of Almorica's atlas is alpha 0; it looks unused). Brightness is the offline guess.
- Preview: https://claude.ai/artifact/Fr4aEjcwLoRZVP7CEQLCQS

### Slice 2: Paint (2026-11-28, awaiting the user's review)

- **Generator** (`mod/src/hidden_sides.c`): `hs_build_edited` applies a map's edits before the light levelling. Each edited tile is cut again along the chosen source tile (a side or top of the map), or only re-mapped (an atlas rectangle). With `HS_RECORD_TILES` it also records which tile each new triangle shows, for the eyedropper. `hs_mesh_sum` moved here from the hook, and `hs_parse_edits` and `hs_format_edit` read and write the format.
- **Checks:**
  - Without edits, `hstest` output is byte-identical to before on 52 maps in modes on, t16 and t13 (ASan/UBSan build).
  - A hand-written edits file applied 6 of 7 edits; the 7th, on a tile with no new face, was reported as missed. Malformed lines are refused with their line number.
  - The DLL still builds.
- **Editor:**
  - Map browser with pictures and saved/unsaved marks.
  - Tile pane: 365 side and 305 top tiles on Almorica, whole tiles only, one per look.
  - Atlas picker, eyedropper, brush with drag, fill, eraser, mirror/turn.
  - Undo/redo; explicit save to `mod/edits/NAME.txt`.
  - Every change re-runs the generator through the server, so the view is what the mod builds.
- Driven in headless Chromium on Almorica: a stroke painted 6 tiles, a fill painted 245, undo took the fill back, save wrote the file. Leaving with unsaved tiles asked first. The test file was then removed.
- Format and keys: `tools/editor/README.md`.
- **For slice 3:** the mesh key is taken from the map file. At Golyat the mesh the game loads differs slightly from the file (ticket 16), so the key may not match in the game. Find out before relying on it. (Answered in slice 3: it matches; the difference was the build.)

- Preview: https://claude.ai/artifact/NN9e8U1nDFzkvGMhPfbi76

### Slice 3: In the game (2026-11-28, awaiting the user's review)

- **The key holds.** At Almorica the game's mesh (dumped with `TORFC_DUMP_MESHES`) is the file's: positions, normals and UVs are identical, only the animated colours differ. Its key, `9810 cc27940e`, equals the file's.
  - The old note that Golyat's loaded mesh differs was wrong. The offline tools were built for this CPU, and FMA rounds a few clips differently.
  - Built for baseline x86-64, as the DLL is, `hstest` gives the game's own counts: Almorica 5094 new vertices, Golyat 384 pieces (as logged in the game in ticket 16).
  - The editor and `tools/hstest/run.sh` now build that way, so the editor shows exactly the game's faces.
  - Golyat itself was not loaded again; its 384 pieces offline match the game's log.
- **The mod reads the edits:** `tor-free-camera-edits/*.txt` next to the DLL, matched by the `mesh` line, read again whenever a map is built. `hs.py noedits` gives the before picture. See docs/mod.md, "Painted tiles".
- **Checked at Almorica:**
  - 23 tiles painted in the editor (water and two bands across the castle back), saved, and copied into the game folder.
  - The log said "23 painted tiles applied, 0 found no new face", and the game built 5226 new vertices, the same count the editor's build gives with those edits.
  - Captures at Yaw 180 with and without the edits, and the same view in the editor, match.
- The game ran muted (`tor.sh` now sends its audio to a silent null sink by default; the user's wish). It used save 001 only; the save files' hashes are unchanged. The game folder is stock again, and the test edits file was removed from the repo.

- Preview: https://claude.ai/artifact/X26jn9eE43dcwHUvowxe7e
- `make editor` starts the editor and opens it in the browser; `make install` / `make uninstall` put the mod and `mod/edits/` into the game folder and take them out again (repo root `Makefile`).

### Slice 4: Every map (2026-11-28, awaiting the user's review)

- **The key holds; no widening.** The 394 map files hold 308 meshes. Under every key, all files have the same positions and normals, so no two different meshes share a key.
  - 72 meshes are shared by 2 to 5 files (158 files). In 66 the variants have another atlas (night, season). In 22 they change a few UVs: Almorica `_t20` 5 triangles, `bg320_32` only float rounding.
  - Some meshes span map numbers (`bg213_01`, `_02`, `_04`, `_05`, `_07` are one mesh).
  - Sharing covers geometry only: an edit names a tile by position, so a variant with other UVs shows its own version of the painted tile.
- **One edits file per mesh.** The editor and the mod both find it by its `mesh` line. A new file is named after the first map file of the mesh (`bg003_01_c0_t00.txt` serves `_t20`).
  - The editor refuses to save in three cases: a second file for the same mesh, a `mesh` line that isn't the map's own, or a key shared by different meshes (none exists).
- **Done mark:** a `done` line in the file, shared by the variants. Set with the Done checkbox (D) and saved with Ctrl+S. The C parser accepts and ignores it. A file with only `done` is kept.
- **Map list:** one card per mesh, with a button per variant, a done/painted badge and an all / not done / done menu. This replaces ticket 20.
- **`tools/editor/meshes.py`:** `groups` lists the shared meshes. `check` exits 1 on a key clash, a malformed edits file, a file naming no known mesh, or two files for one mesh. `make install` runs `check` first; slice 5's package check can reuse it.
  - Its parse check is rough (line shapes only); the editor runs the C parser on every save.
- **Checks:**
  - Python and C keys agree on 167 cached maps.
  - Driven in headless Chromium:
    - painted 52 tiles on `bg003_01_c0_t20` and marked it done; it saved to `bg003_01_c0_t00.txt`;
    - opening `_t00` loaded the same 52 tiles and the done mark;
    - the list and the filters show it;
    - a duplicate file turns painting and Done off.
  - Through the API: wrong mesh, malformed line, done-only and empty saves.
  - `hstest` applies the file to both Almorica meshes (52 of 52 each).
  - The DLL builds.
  - Not run in the game: the hook was unchanged.
  - The test file was removed.
- Preview: https://claude.ai/artifact/TZQBGK7gFrBN8sauzD7uj6
- **Not coupled: three night versions that add geometry** (`bg300_50`, `_53`, `_54`, `_t20` against `_t00`).
  - Each night file adds 86 to 110 triangles: small objects scattered over the map, mostly flat tops with a few short walls. It removes at most 4 tops.
  - The day mesh is otherwise untouched, so the day's edits would almost all apply at night.
  - Left as separate meshes (user, 2026-11-28: only if really necessary). If repainting them gets tedious, the cheap fix is a "start from the day version's tiles" button in the editor, not a format change.

### Slice 5: Shipping (2026-11-28, awaiting the user's review)

- The user chose a folder in the zip over a table compiled into the DLL. The mod already reads the folder, and new paint can ship without rebuilding the DLL.
- **The zip** (`tools/package.sh`) holds `tor-free-camera-edits/` with every `mod/edits/*.txt`, with Windows line endings (the parser treats `\r` as a space). The folder is there even with no edits yet. The zip comes out byte for byte the same on a second run.
- **`meshes.py check` runs first.** On top of slice 4's checks, it now runs the generator itself (`hstest`) over each file on its mesh: a file the mod's parser refuses fails the release. Painted tiles that find no new face are listed but don't fail it.
- **Readme:** install copies the folder, uninstall deletes it, and the known limits say what the files are (coordinates, no game images) and that without them the rules fill every side.
- **Checks:**
  - A test file (10 real tiles, one on a cell with no new face, done) was packaged.
  - Unzipped, it is CRLF, and `hstest` applies it to both Almorica meshes (10 applied, 1 missed).
  - Three cases stop the package before the DLL is built: a second file for the mesh, a malformed line the Python check catches, and a line only the C parser refuses.
  - With no edits, the zip holds the empty folder.
  - The test file was removed.
  - Not run in the game: the mod's reading of the folder is unchanged since slice 3, and CRLF was checked with the same parser offline.

### Next (written 2026-11-28, end of the session that built slices 1-3)

Work is on branch `ticket-19-editor` (not merged into master yet; ask the user before merging).

1. **Slice 4: variants share edits.** Done 2026-11-28, see "Slice 4" above; kept here for the record.
   - Group the map files by mesh: same vertex count and `hs_mesh_sum`. Then check offline, over all 394 files, that no two different meshes share a key. If any do, widen the key (hash all positions) in `hs_mesh_sum`, the hook and the editor together.
   - In the editor, opening a variant whose mesh already has saved edits (under another file name) loads and saves those, and the map list shows variants grouped or marked as sharing.
   - The mod already matches by the `mesh` line, so one file serves every variant with that mesh. Two files for one mesh: the mod takes the first one it finds, so the editor must not create a second.
2. **Slice 5: shipping.** Done 2026-11-28, see "Slice 5" above. The release carries the edits: compiled into the DLL (a generated C table) or as `tor-free-camera-edits/` in the zip. `tools/package.sh` (ticket 11) gains a check that every edits file parses and names a known mesh. Ask the user which.
3. Other open tickets waiting on the user's triage: 17 (DirectInput Camera Mode), 18 (map objects turn with the camera), 21 (brazier glow through walls). Tickets 01 and 11 still note a pending OK.

### Full block brush (2026-11-28, awaiting the user's review)

- **Asked by the user:** the eyedropper took one half of a wall block, so a fill repeated that half (Almorica, `bg000_01_c1_t00`). The game's walls draw a block, one cell by two steps, as two tiles. A **Full block (K)** button next to Mirror paints with both halves.
- **What the game does** (stock side tiles, 80 maps):
  - About half of all vertical pairs of whole tiles are one atlas patch cut in two.
  - In runs of exactly two, the lower tile is an odd number of steps below the column's top in 87% (5250 of 6051).
  - So blocks are counted down from the top of the wall, not from height 0: absolute parity is 50/50.
- **How it pairs:** the other half is the neighbour that continues the tile in the atlas; failing that, the one the stock column's top gives.
- **How it paints:** a painted tile gets the top half if it is an even number of steps below the top of its run of new tiles, else the bottom half. Brush and fill alike.
- **No format change:** each tile is still one `side` line, so saved edits and the mod are untouched.
- **Checked** in headless Chromium against a second server on another port, with every save request blocked.
  - Almorica, the user's pick `side +x 2 11 6`:
    - pairs with step 7;
    - fills of both back walls alternate 6 and 7 from the top down;
    - two undos give back the saved 289 tiles.
  - 87 of the map's 107 whole side tiles find another half; the rest sit on one-step walls.
  - Turn 180° swaps the halves; a top is refused with a message.
  - `mod/edits/bg000_01_c1_t00.txt` was not changed (same hash as the backup in `analysis/edits-backup/`).
