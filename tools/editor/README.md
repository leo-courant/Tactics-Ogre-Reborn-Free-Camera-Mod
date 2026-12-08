# Hidden Sides editor

Ticket 19. A local web page for finishing each battle map's Hidden Sides by hand. It shows a map with the faces the generator builds, and you paint the map's own tiles onto those new faces.

## For artists: clone, paint, commit, push

Ticket 52. Everything you paint is saved in the repo, in `mod/edits/`, and tracked by git. Nothing else is needed from anyone's machine but the game itself.

**You need:**
- Linux (macOS may work but is untested), `git`, `python3` with its `venv` module, a web browser and internet;
- **your own copy of Tactics Ogre: Reborn (Steam).** The editor reads the battle maps from the game's `Data/bg` folder. They are the game's copyrighted data, so they are not in the repo and can't be: each artist uses their own install. Nothing needs extracting; the editor reads the files as Steam installed them;
- **Zig 0.17.1**, which builds the mod's own generator for the editor: the three commands in [docs/mod.md](../../docs/mod.md#build) (one folder in `~/.local/opt`, nothing system-wide), or set `ZIG=/path/to/zig`.

**Steps:**

1. Clone the repo and go into it: `git clone URL tactics-ogre-reborn-free-camera && cd tactics-ogre-reborn-free-camera`.
2. Start the editor: `make editor`. It opens http://127.0.0.1:8765/ in the browser.
   - It finds the game in your Steam libraries by itself. If it doesn't, it stops and says so; point it at the game folder with `make editor GAME="/path/to/Tactics Ogre Reborn"` (or `tools/editor/run.sh --open --bg "/path/to/Tactics Ogre Reborn/Data/bg"`).
   - The first start takes a few minutes: it makes a Python venv with Pillow, builds the generator, and reads every map once. Later starts are quick.
   - `--port N` (through `run.sh`) runs it on another port.
3. Paint (Using it, below) and **save with Ctrl+S**. Each save writes one text file in `mod/edits/`, named after the map (`bg003_01_c0_t00.txt`). Nothing is kept in the browser: a map not saved is lost when you leave it (the page asks first).
4. Commit and push your maps:
   ```sh
   git status mod/edits/          # the maps you saved
   git add mod/edits/
   git commit -m "Paint bg003_01 (castle walls)"
   git pull --rebase && git push
   ```
   Pull before you start painting, and say which maps you take, so two people don't paint the same map at once: one map is one file, and two versions of it conflict.

Everything else the editor writes is in `analysis/` and is not committed: the venv, the generator it builds and the maps it decodes from the game (game data). Deleting `analysis/` costs nothing but the next start's time.

## Running it

```sh
make editor                  # starts it and opens http://127.0.0.1:8765/ in the browser
tools/editor/run.sh          # the same without opening the browser
```

To see your painted tiles in the game, `make install` copies the mod and your painted tiles into the game folder (`meshes.py export`, below); `make uninstall` makes the game stock again.

- The first run makes a Python venv with Pillow in `analysis/editor/venv`. Pillow decodes the BC7 atlas.
- The server reads the maps from the game folder and listens on this machine only. It looks for the game in Steam's folder (native or Flatpak) and the other libraries Steam lists; `--bg DIR` (the game's `Data/bg`) or `make editor GAME=DIR` points it elsewhere. Without the maps it stops with a message saying how to point it at them.
- It needs Zig to build the generator (below): `$ZIG`, else `~/.local/opt/zig-x86_64-linux-0.17.1/zig` ([docs/mod.md](../../docs/mod.md#build)), else a `zig` on the PATH. Without it, it stops and says so.
- Everything it decodes from the game is cached in `analysis/editor/cache/`, which is gitignored.
- It builds `tools/hstest` and `tools/hstest/render.c` into `analysis/editor/` whenever their sources change. The new faces are always built by the mod's own generator, `mod/src/hidden_sides.c`.
- The page loads three.js from jsDelivr, so it needs internet. Game data never leaves the machine.
- Texels the game cuts out (alpha 0 in the atlas: a fringe's gaps, windows) are cut out here too, on the map's own faces and the new ones, so a see-through tile shows as it does in the game (ticket 46; before, they were drawn in their colour).
- The texture repeats past the atlas's edge, as the game samples it: `bg111_01`'s faces with texture coordinates above 1 (its tiles on the atlas's right half) showed as holes and stretched edge texels before (ticket 75).

## Using it

- **Maps… (L)** lists every map with a picture of it in the Default View, how many painted tiles it has saved, whether it is marked done, and its holes mark with the note. Type in the box to filter by file name; the menu beside it shows all, not done, done, or holes / missing pieces.
  - **Only battle maps are listed** (ticket 23). Maps the game itself marks unused and cutscene stages are hidden; **show all** beside the menu brings them back, each card saying why it isn't a battle. The list is [not-battles.txt](not-battles.txt), below.
  - **Story rooms are never listed** (ticket 42), not even with **show all**, nor in the map menu: the mod ignores paint there (Story rooms, below). Their edits files stay in `mod/edits/`.
  - **The count** beside it is the progress on what there is to paint (ticket 42), for example `149 shown. 243 battle maps (21 others hidden): 94 done, 78 with painted tiles, 6 with holes. 39% done`. Every number after "shown" counts the battle maps' cards only, with or without **show all**: a card is one map, with its variants and its other meshes, painted once in one edits file, so it counts once. The maps **show all** brings back are shown but not counted. The share done, in bold, is rounded to the nearest percent, and reads 100% only when every battle map is done. A done mark counts once it is saved.
  - Variants of a map with the same mesh (`_t00`, `_t20`, and sometimes other map numbers) share one card. Its buttons open each variant: they show the same painted tiles in their own colours.
  - So do the meshes of one map ([same-maps.txt](same-maps.txt), ticket 24): a map whose floats differ in the last bits, or a later or night version with a few cells changed (`bg000_05` and `bg000_52`, `bg021_03` and its night `bg021_04`). The card says **Same map**, and a dot parts the meshes among its buttons. You paint the map once: the tiles show on every mesh, and a tile one mesh doesn't have is skipped there (the stats line counts it as missed). Open each mesh to paint what only it has.
- **Done (D)** marks the map as finished, for every variant and mesh that shares it. It is saved with Ctrl+S like the tiles.
- **Has holes / missing pieces (O)** marks a mesh whose geometry the generator gets wrong: a hole, a gap or a missing 3D piece that painting can't fix. A box beside it takes a short note on where (optional; Enter leaves it). It is shared by variants and saved with Ctrl+S, like Done. `python3 tools/editor/meshes.py holes` lists the marked meshes, so they can be fixed in the generator later.
- **Tools:**
  - **View (V):** drag turns the view, right-drag pans, the wheel zooms.
  - **Eyedropper (I, or Alt+click):** takes the texture of any face, whether a map face, a top, or a new face.
  - **Brush (B):** paints one tile per click; drag to paint a stretch.
  - **Fill (F):** paints every new tile of the wall (one plane, tiles joined by an edge). With Shift it paints only the wall's unpainted tiles.
  - **Eraser (X):** gives tiles back to the generator.
  - **Select (S):** drag a rectangle of tiles on any wall to copy it (ticket 30). The wall can be the map's own, facing any way (a castle front with its gate and windows), or new faces, painted or not.
    - It is copied as it looks from the front: each tile keeps the texture it shows, as the eyedropper would take it. A tile the wall doesn't have stays empty and is skipped when pasting.
    - The copy shows under the brush, drawn a cell wide by a step tall per tile, as on the wall. Ctrl+C copies the selection again.
  - **Paste (Ctrl+V):** shows the copy on the new faces under the pointer before anything is painted. The tile under the pointer takes the copy's bottom-left tile.
    - Tiles that land on a new face are outlined green and show their texture. Tiles that find no new face are outlined red and are skipped. The status line counts both, and how many are painted already.
    - Click to place it, as one undo step. Shift+click paints only the unpainted tiles. M (or Mirror beside the copy) mirrors it left to right. Esc stops pasting.
    - The preview shows the texture without the generator's light; the light comes once it is placed.
    - Moving off the wall keeps the preview on it, so a copy can hang over its edge.
    - The copy stays when you open a variant with the same mesh, and is dropped when you open another map: it names tiles of this map.
  - **Base (U):** cuts blocks of a floating map's base (ticket 48). A block is the base under one cell. Turn the view (Q / E, or a Yaw button other than 0°) to see the base.
    - Click a **top**: that cell's block becomes as thin as it may be (the least thickness the generator keeps under the cell's lowest top: one cell, or the map's usual thickness where that is less).
    - Click a **side** (the map's own or a new face) or an **underside**: the block ends just above the step you clicked. Each click on an underside takes one step more.
    - **Drag** to go on over more cells at the same level; a drag that starts on a top makes each cell as thin as it may be.
    - **Shift+click** (or Shift+drag) gives blocks back to the generator's base.
    - The yellow box under the pointer shows what a click takes away; the readout gives the cell, its top and where its block ends now. Cut blocks are outlined in pink at their new underside (with G).
    - A cut only ever takes the bottom of a block away: the tops stay, and the generator closes whatever a cut opens, with faces textured like the rest of the base (and paintable). A cut goes through the game's own sides too, on turned views only: the Default View (0°) still draws the game's picture.
    - **On the twelve sky maps** (`bg111_01` to `bg111_12`, ticket 60, [ADR 0006](../../docs/adr/0006-sky-maps-floating-staircase-shaped-by-hand.md)) the tool also **deepens** a column:
      - **Ctrl+click a side or an underside**: the block goes one step deeper. Each Ctrl+click takes one step more.
      - **Ctrl+click a top**: the block goes down to where the game's own side under it ends, as the Default View shows it (the readout says "the game's own side to step N"). A cell with no side of the game's own goes one step deeper.
      - The **Deepen** button (J) is the Base tool with every click a Ctrl+click: plain clicks and drags deepen, Shift+click still gives blocks back. Other maps refuse it.
      - **Ctrl+drag** goes on over more cells at the same level; a Ctrl+drag that starts on a top takes each cell down to its own game side's foot. A cell already deeper is left as it is.
      - Never below the map's lowest point; the readout says "as deep as it may go" there.
      - The yellow box under the pointer shows what a click takes away, a light blue one what it adds. Deepened blocks are outlined in light blue at their new underside, cut ones in pink (with G).
      - A plain click on a deepened block's side brings its foot back up to that step; Shift+click gives back the starting shape.
      - Whatever ends at a new foot, cut or deepened, ends in the game's crumbling tile, with no face behind its rock points, as everywhere on these maps (ticket 59). The rows above it take a solid tile. Every new face is paintable.
    - Only floating maps have a base; on other maps the tool says so. Cuts go into the same undo, redo and save as tiles.
  - With a painting tool, the left button is the tool, right-drag turns, and Shift+right-drag pans.
- **Map tiles** (right pane): every whole tile of the map (one cell by one height step), sides and tops, one per distinct texture, most used first. Click one to paint with it.
- **Atlas** (right pane, A): drag a rectangle anywhere on the map's texture sheet.
- **Full block (K)** paints whole blocks instead of half tiles. The game draws one block of a wall (a cell wide, two steps tall) as two tiles, a top half and a bottom half. With Full block on, a side tile you pick (eyedropper or tile pane) brings its other half along, and the brush and fill give each tile the half its place on the wall asks for: the top half at the top of the wall's column, then alternating down. The swatch shows the whole block.
  - The other half is the tile above or below that continues it in the atlas (one patch cut in two). When neither does, it is the one the stock wall's top says: blocks are counted down from the top of the wall, as on 87% of the game's own two-tile blocks.
  - Tops, atlas rectangles and side tiles with no whole tile above or below paint on their own; the status line says so.
  - Nothing changes in the edits file: each tile is still one `side` line.
- **Mirror (M)** and **Turn 90° (R)** change the texture you are painting with. Turned 180°, a full block's halves swap. The swatch shows it as it will look on the wall: a tile keeps the look it had where you picked it.
- **Undo (Ctrl+Z), Redo (Ctrl+Y), Save (Ctrl+S).** Nothing is written until you save. Leaving a map or the page with unsaved tiles asks first.
- Only new faces can be painted, never the map's own.
- **Floating maps (ticket 34)** show what the mod draws: at the Default View (Yaw 0, the **0°** button or the 0 key) the game's map whole and the new faces it always had; turned any other way, the island's base with its front faces and lids, and without the game's triangles the base stands in front of. The stats line says how many of each. The base's walls and front faces are tiles like any other (ticket 48): front faces are `+x` and `+z` tiles. Its lids and the backings behind see-through tiles have no tile of their own: the pointer readout says so, and the eyedropper, brush and paste skip them.
- A tile taken from a partial face (less than a whole cell by one step) leaves gaps where it has no texture. The eyedropper warns when that happens.

## The edits file

There is one file per mesh in `mod/edits/`. It holds coordinates only: which of the game's own textures each tile shows, never pixels (ADR 0001, 0003). `hs_parse_edits` in `mod/src/hidden_sides.c` reads it.

- **Variants share it.** Many map files are variants with the same mesh and another atlas (night, season) or a few other UVs: 394 files hold 308 meshes. An edit names a tile by where it sits, so every variant shows its own version of the painted tiles.
- **So does one map's every mesh** (ticket 24). [same-maps.txt](same-maps.txt) lists the maps that come as several meshes, one line each (13 lines: 308 meshes make 287 maps). Edit the list by hand to join or part meshes; `meshes.py similar` suggests it.
  - A file belongs to the map of its **first** `mesh` line. The list decides which meshes that map has; any other `mesh` lines in the file don't count.
  - **Your files are never rewritten for the list.** `meshes.py export DIR` writes the copies the game reads, one per map, with one `mesh` line per mesh of the map. `make install` and `tools/package.sh` use it, so a change to the list reaches every map at the next install, with nothing to re-save.
  - **A map with several files** (painted apart before the list joined them) is merged by the export: the main file wins a tile painted in both, the done mark is kept if any file has it, and holes notes are joined. The main file is that of the first mesh the list names that has one. The editor shows the map merged and saves it into the main file. It never changes or removes the others, so a tile erased in the editor that another file paints comes back; the status line says so.
- **Found by its `mesh` lines**, not its name, by the editor and the mod alike. A new file is named after the first map file of its map (`bg003_01_c0_t00.txt` serves `bg003_01_c0_t20` too; `bg000_05_c0_t00.txt` serves `bg000_52_c1_t00` too).
- A file with no painted tiles, no cuts and no done or holes mark is removed.

```
# comments start with #
mesh 9810 cc27940e                  the mesh it was painted on: vertex count, hs_mesh_sum (hex); one line per mesh of the map
-x 1 5 18 side +x 2 5 18            a tile, then what it shows
-x 1 5 17 top 5 5 r2
-z 3 2 4 rect 0.5 0.25 0.52 0.29 m
+z 9 10 16 side +z 9 10 17           a front face of a floating map's base (ticket 48)
base 10 7 16                        a cut of a floating map's base (ticket 48)
foot 8 4 -5                         where a sky map's column ends, cut or deepened (ticket 60)
done                                the user marked this mesh finished (the mod ignores it)
holes roof back open at the -x edge  the user marked holes or missing pieces, with an optional note (the mod ignores it)
```

`story room` is one more line, written only by the export into `story-rooms.txt` (see Story rooms): the meshes the file names get no Hidden Sides.

- **The tile:** the new face's direction (`-x` or `-z`; `+x` or `+z` for a floating map's front faces), its plane (the x or z where it stands), its cell along the other axis, and its height step (whole steps of 1/√6 from 0).
- **What it shows:**
  - `side F PLANE CELL STEP`: the side tile of the map facing F (`+x`, `-x`, `+z`, `-z`) at that plane, cell and step.
  - `top X Z`: the top over cell (X, Z), its uppermost layer.
  - `rect U0 V0 U1 V1`: a rectangle of the atlas, where V0 is its top row.
- **Options:**
  - `m` mirrors: u becomes 1 − u, where u runs along the cell's axis and v up the tile, both 0 to 1.
  - `r1`, `r2` or `r3` then turns the source that many times, (u, v) becoming (v, 1 − u) each time.
  - The editor writes these so that a tile looks as it did where it was picked.
- A later line for the same tile wins.
- **`base X Z K`** (ticket 48): the block of a floating map's base under the cell whose corner is (X, Z) ends at height step K instead of further down. It only raises the underside, never above the least thickness under the cell's top (a higher K is taken as that), and is skipped on a cell with no base (counted as missed). The editor writes these after the tiles, one per cut cell; a later line for the same cell wins. Why in this file and not a file of its own: a cut belongs to its map's mesh like the tiles, so the `mesh` lines, the export, merging and the mod's lookup all serve it as they are, and a file without `base` lines reads and builds exactly as before.
- **`foot X Z K`** (ticket 60): on the twelve sky maps only, the column under the cell whose corner is (X, Z) ends at height step K, above the generator's underside (a cut, as `base`) or below it (deepened). It never goes above the least thickness under the cell's top, nor below the map's lowest point (a K past either is taken as that). On other maps it is counted as missed.
  - Why a new kind of line: a `base` line below the generator's underside changes nothing, and ticket 59's staircase raised many undersides, so an older `base` line read as a foot would deepen a column the user never deepened. Files without `foot` lines build exactly as before.
  - The editor writes a `foot` line for every cell edited on a sky map, after the tiles and the `base` lines. A cell keeps the `base` line it was read with until it is edited again; then that line becomes a `foot` line. For one cell the later of its `base` and `foot` lines wins.
- **How it is applied:** the generator builds its faces, then cuts each edited tile's triangles again along the triangles of the chosen source tile, and textures each part through the one it lies on.
  - They keep the near light (ticket 16) and take their draw group from the source.
  - A rectangle only changes the UVs.
  - An edit whose tile has no new face is counted as missed and skipped.
  - Cuts and feet come first: the generator moves those blocks' undersides before it builds anything, so every wall, front face, lid and hidden game triangle follows from them, and a tile edit can name a face a cut or a deepening opened.
  - Without edits the generator's output is unchanged byte for byte.

## Which maps are battles

[not-battles.txt](not-battles.txt) names the maps that are no Battle's, one map file a line with why: 44 of the 287 maps. It is made from the game's own name for each map file ([docs/battle-maps.md](../../docs/battle-maps.md#which-file-is-which-map)), quoted on each line:
- 20 the developers marked unused: every `_99` map (`debugMapNN`), two opening maps and the `bg999_02` test map. Mt. Wyebri 10 to 16 and 21 are marked unused too, but stay listed: the user chose to keep them;
- 2 cutscene stages named after a story scene (`Demo 04-3`, `Chapter4 01`);
- the 22 `bg2xx` event rooms: castle halls, ruined houses, docks, a church, two execution grounds, a grassland, Deneb's shop.

A card is listed only if none of its files has a battlefield's name: `bg000_05` stays, as its `op_bg000_05(unused)` mesh is one map with Golyat's west quarter.

- A name hides its whole card: its variants and its map's other meshes (same-maps.txt).
- The 22 event rooms and `Chapter4 01` (`bg009_03`) are story rooms: the editor leaves them out even with **show all**, found by their picture, not by this list (ticket 42). So **show all** brings back 21 cards: the 20 unused maps and `Demo 04-3`.
- Only the editor's list reads it. The mod, `make install` and the export don't: Hidden Sides and painted tiles apply on every map but the story rooms, which are found another way (below).

## Story rooms

The story scenes' rooms (ticket 40) are drawn by the game as a painted picture of the whole scene over a stand-in mesh ([docs/battle-maps.md](../../docs/battle-maps.md), "Painted story rooms"). Anything the mod adds there would be wrong, so they are left as the game draws them.

- **Found in the map files:** a file that carries a painted picture (`bgNNN_XX_p00`) is a story room's, and so is every mesh of its map. That is the 38 `bg2xx` files and `bg009_03`: 24 meshes. Nothing is listed by hand.
- **Your files are kept.** Edits files for story rooms stay in `mod/edits/`, but the export leaves them out, so the game never reads them. `meshes.py check` names them.
- **`story-rooms.txt`**, written by the export next to the maps' files: a `story room` line, then one `mesh` line per story-room mesh. The mod builds no Hidden Sides and applies no painted tiles to a mesh it names, and its log says so.
- `check` refuses a map where some files carry a picture and others don't: a battle map would lose its Hidden Sides.
- The editor doesn't list them (ticket 42), with or without "show all", and they are not in its count: `/api/maps` leaves out every map file of a story-room mesh.
- No battle table naming a Battle's map file was found (ticket 23 says where it was looked for), so the list is kept by hand from the names; the game's files don't change.

## For scripts

`tools/editor/meshes.py` groups the map files by mesh key (`groups`), suggests which meshes are one map (`similar`), and checks everything above (`check`, exit 1 on a problem):
- no key is shared by two meshes with different geometry (every position and normal compared);
- every edits file names meshes of map files (maps with several files are noted: the export merges them);
- `same-maps.txt` names known map files, at least two meshes a line, and each mesh on one line only;
- `not-battles.txt` names known map files;
- no map has files with a painted picture and files without (story rooms);
- the generator itself (`tools/hstest`, the mod's own parser) accepts each map's file as exported and applies it to each mesh of the map. Painted tiles that find no new face are listed but don't fail the check.

`meshes.py similar` compares every two meshes of the same size, as their triangles rounded to 0.01 in any vertex order. It lists the pairs that share at least 80% of their triangles (the triangles both have over the triangles either has). Above 0.92 they were all one map; between 0.80 and 0.90 some were and some were only flat strips alike, so the list is checked by eye. The result is cached in `analysis/editor/cache/similar.json`.

`meshes.py holes` lists every mesh marked as having holes or missing pieces: its edits file, the map files with that mesh, and the user's note.

`serve.py --edits DIR` (also through `run.sh`) reads and saves the edits in another folder, for tests that must not touch `mod/edits/`.

`make install` and `tools/package.sh` run the check first, so a bad file never reaches the game or a release. On the game's 394 files it finds no clash, so the 64-sample key is enough.

`hstest VERTS NEW MODE EDITS SHOWS` applies an edits file. It also writes, per new triangle, a line in the same format that names the triangle's tile and what it shows, and that is how the eyedropper reads new faces. The stats line ends with the mesh key and how many edits applied.
