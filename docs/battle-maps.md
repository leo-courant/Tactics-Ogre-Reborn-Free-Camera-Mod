# How battle maps are built and drawn

What a battle map is on disk and in memory, how it reaches Direct3D 11, and why its Hidden Sides are missing. Found in ticket 12 (2026-11-27) on the stock Steam exe. Addresses are RVAs for this build only (add `0x140000000` under Wine). The mod finds code by the byte patterns in [Hook points](#hook-points), never by these numbers ([ADR 0001](adr/0001-stock-exe-runtime-mod.md)).

## In one paragraph

A battle map is one mesh: a non-indexed triangle list laid over a grid of cells, each cell a flat (or 3-step sloped) top at some height. The PSP-era artists modelled only what the Default View sees: tops, and side faces that face +x or +z (towards the stock camera). **No map has its −x or −z sides.** Across all 394 map files, 0.9% of the riser area facing −x/−z exists. Castle walls and houses aren't separate models. They are tall cells of the same grid, so the castle "walls" are +x/+z risers and their backs, like every step's back, were never made. Each frame, the map's render function hands the renderer a pointer to the mesh in CPU memory, and the renderer copies it into a shared vertex buffer and draws it. So the mod can add the missing faces by giving the game more vertices to draw, built at runtime from the mesh the game has already loaded.

## Which file is which map

| Map | File (`Data/bg/`) | Grid (x × z) | Max height | Triangles |
|---|---|---|---|---|
| Golyat, the prologue Battle | `bg000_01_c1_t00.dat` | 13 × 19 | 14 | 1,742 |
| The gates of Almorica Castle | `bg003_01_c0_t00.dat` | 23 × 17 | 30 | 3,270 |

Both were confirmed in the running game: the map pack's name is in memory, and the map's draw call has exactly the file's vertex count (0x146a and 0x2652). Careful: the game also opens other map files around a Battle. On the way into Almorica, `bg009_01_c1_t00.dat` showed up in memory, but it isn't the battlefield.

**The game names every map file** (ticket 23). `Data/system/system_data.dat` (decrypt, then the zip's `pack`) holds each path, `bg/bgNNN_XX_cN_tNN.dat`, followed by a UTF-8 Japanese name, NUL-terminated: the place (`港町ゴリアテ`, port town Golyat, for `bg000_01`; `アルモリカ城城門前`, before Almorica Castle's gate, for `bg003_01`), a room for the event stages (`bg2xx`: castle halls, ruined houses, a church, execution grounds, a shop), or a developer's note. The developers marked their leftovers `(unused)`: every `_99` file (`debugMapNN`), the opening maps `op_bg000_*`, Mt. Wyebri 10 to 16 and 21, and `bg999_02` (`テスト用`, for testing). `Data/WarrenReport/common/btl_image_bgNNN_XX.dat` adds a picture for each of 117 story Battles. No battle table was found that names a Battle's map file; the editor's list of non-battles ([tools/editor/not-battles.txt](../tools/editor/not-battles.txt)) is made from these names.

The file name reads `bg<map>_<variant>_c<?>_t<?>`. The `t` part looks like time or weather (`t00`, `t10`, `t20` share the geometry). The 99 files in `Data/bg/back` are the blurred backdrops. `Data/object` holds the units' sprite sets (`Adult_f`, `Archer_f`, …), not map props.

## The map file

Tools: `tools/mapfile/decrypt.py` (decryption) and `tools/mapfile/bgmap.py` (reading, census). Both are analysis-only; decrypted data stays out of git.

1. **Encryption.** Every `Data/**/*.dat` file is lightly scrambled. The scheme is gibbed's `DataBogoCrypt` from [Gibbed.LetUsClingTogether](https://github.com/gibbed/Gibbed.LetUsClingTogether) (zlib licence): rotate the whole buffer left by 3 bits, then XOR with two small key tables.
2. **Zip.** The result is a zip holding one file, `pack`.
3. **`pakd`.** `pack` is `"pakd"`, a count, offsets, then ids. Entry 0 is the map. Each other entry is a `btx` texture set for one numbered map object (`Mapobj05`, `Mapobj09`, …). The ids list those numbers.
4. **The map chunk.** Offsets are relative to its name, at +0x10.
   - Header: size, then ten section offsets (A to J), then six u16: cell count, ?, 32, width (x), depth (z), max height.
   - **A, one record per cell** (x fastest). Each record lists the triangles that belong to the cell, as (first vertex, next, next, owner x, owner z), from `+0x70`. Two fields of the header are read (ticket 16, on Golyat):
     - `+0x46` (u8): the cell's height in steps;
     - `+0x48` (u8): its terrain type, probably the one the game names under the cursor (Grass, …). Golyat's water is all `06`; its house cells take values from `0a` to `16`. Across all maps the types don't map to fixed atlas columns. The mod doesn't use these fields: it reads only the mesh.
   - **C, textures**, as `btx` (format 13 for the 2048×1024 colour atlases; `_m*.tga` is a same-sized 8-bit-per-channel companion). The shaders (`bg`, `bg_2` in `Data/Shaders/Shader.dat`) blend layers through `tIndexTexture`, `tBlendMask` and `tBlendTexture0..7`, all read through the vertex UVs.
     - Format 13 is BC7. The first btx of the section is the map's colour atlas: width and height are u16 at `+8` and `+0xa` from `"btx"`, and the blocks start at `+0x60`. `tools/hstest/atlas.py` decodes it.
     - **Layout.** Tops are painted in the atlas's left columns, 1/16 of its width each, one material per column. On Golyat these are dirt, grass, cobblestone and water. The side faces' tiles fill columns further right. Each riser tile's paint fits where it sits: its top tile shows the edge of the top above it (a grass overhang, the side of a pool), its bottom tile what it stands on (a water line).
   - **D, the mesh**, wrapped in a small model container. The vertex block header reads size, count, 36 (stride), 32 (data offset). Then come count vertices of 36 bytes: position xyz, normal xyz (f32), colour (BGRA), uv (f32). Triangle k is vertices 3k..3k+2.
     - Units: x and z in cells, y in steps of 1/√6 (0.408).
     - A second stream follows: count × 8 bytes, two colours per vertex.
   - Sections B and E to J weren't decoded.
   - **Painted story rooms (ticket 33).** 39 map files carry one more texture inside section D, after the mesh: `bgNNN_XX_p00`, 2048×2048, BC7 (three files also have a `p01`). It is a painted picture of the whole scene in the Default View. They are the 38 `bg2xx` files (the event rooms) and `bg009_03`; no other file has one.
     - **The game shows the picture, not the atlas.** Seen in the game for `bg206_01` (ticket 05's capture `m1-yaw000.png` is its `p00`). The mesh's UVs still point into the section C atlas, which on these maps is a leftover: a checkerboard on `bg206_01`, a tower wall on `bg214_01`'s guillotine. How the game lays the picture on the mesh wasn't looked at (the exe has an `mTexProj` constant).
     - **The mesh is a stand-in under the picture.** Drawn from the Default View at 64·√2 pixels per unit, `bg214_01`'s mesh lies exactly on its picture: the painted guillotine is one flat +x board (x = 7, z 5 to 6) and a +z triangle under its rope, the wooden platform a plain block.
     - **`tools/hstest/render.c` and the editor draw these files with the atlas**, so they don't show what the game shows: ticket 39. The mod never turns the view there: story scenes play through camera slot 1 ([camera-code.md](camera-code.md)).
     - **The mod leaves them as the game draws them** (ticket 40): no Hidden Sides, no painted tiles. `BgMap.pictures` lists a file's pictures; `tools/editor/meshes.py` derives the story rooms from it at install.
5. **`bg_common.dat`** has another layout and wasn't decoded. The map objects have no geometry: they are sprites ([camera-code.md](camera-code.md#map-objects)), and their sprite data isn't in it (ticket 18).

## Terrain: a height grid with only the stock-facing faces

`bgmap.py census Data/bg` sorts every triangle by normal and compares the risers each cell edge needs (a drop to a lower neighbour, or to height 0 off the map) with the risers that exist:

| | All 394 map files |
|---|---|
| Faces up, +x, +z | always present |
| Riser area facing −x/−z that exists | 3,877 of 411,543 cell-steps (0.9%), on 75 maps, mostly at odd angles |
| Pure grid maps (tops, +x/+z risers, nothing else) | 347 |
| Maps with sloped tops (normal (±0.77, 0.63, 0): a 3-step rise across a cell, in any of the four directions) | 116 |
| Maps with walls off the grid's axes (e.g. `bg006_01`, normal (−0.95, 0, 0.32)) | a few |

On both test maps every +x/+z riser is present, and every −x/−z riser is absent: Golyat needs 445 riser cell-steps, Almorica 849. Every existing side face has the same texture density (about 2,000 atlas texels per cell-step), so no face lacks texture coordinates. The atlas looks uniquely painted per face.

`bgmap.py heights` prints the grid. On Almorica the castle is columns x = 0–2 at heights 27–30 (the gate cells at x = 0 have no top), against a battlefield of 2–11.

## The gaps seen in ticket 05

| Gap | What it is | Evidence |
|---|---|---|
| Step risers and cliffs | **Absent.** The −x/−z risers were never modelled. | Census; culling off brings back nothing there |
| Map outer edges | **Absent** on the −x and −z sides. The +x and +z edges exist (Almorica's first triangle is the x = 23 edge). | Census |
| Castle walls (Almorica) | **Culled, and absent behind.** The walls are one-sided +x/+z risers of tall cells; from behind, back-face culling drops them. Their own backs, and the map edge behind the castle, were never modelled. | Culling off (below) makes the castle reappear, mirrored |
| House backs (Golyat) | **Absent.** Both roof slopes exist; the wall under the back slope doesn't. So from behind you see a roof slope with nothing under it. | Culling off barely changes Golyat |
| Flat olive risers (Almorica, 90°) | **Present and textured**, with plain paint. They are +x/+z faces the Default View hides behind taller cells, so the artists left them flat. | Every side face has normal UV density |

## Culling experiment

The cull mode comes from a byte in each material (`+0x1d`: 0 none, 1 back, 2 front). Three draw paths map it through a small table they build from immediates (`{NONE, BACK, FRONT}` = `{1, 3, 2}`), at `0x46009`, `0x4674c` and `0x5948e`. Writing 1 over the 3 and the 2 in all three sites (memscan, in the running game) turned culling off everywhere.

- **Default View: no change.** A pixel diff of 0° before and after shows only animated sprites, scrolling text and the cursor.
- **Almorica, 180° and beyond:** the castle walls come back, but only as the reverse of their front faces. From behind you look into each wall from the inside, so a thick wall reads as a hollow, empty box: the face that would close it on the near side was never modelled. The walls now hide much of the battlefield. Some far-side risers show through the blocks the same way, and most steps still float.
- **Golyat:** almost unchanged, because the missing house walls and risers don't exist to un-cull.

Captures (in `analysis/harness/`, gitignored):
- Almorica stills: `t12-cull-on-*` and `t12-cull-off-*`.
- Golyat stills: `t12-g-cull-*`, and side-by-side pairs in `t12-g-pair-*`.
- Full-turn clips: `t12-spin-cull-on.mp4` and `t12-spin-cull-off.mp4`.

## How the map reaches Direct3D 11

1. **Load.** `BgManager` (code around `0x2da000`–`0x2e1000`) keeps the whole decrypted `pack` on the heap for the Battle.
   - The game rewrites every vertex's colour alpha byte: 0xff in the file, 2 to 30 in memory. It roughly tracks height, purpose unknown.
   - A `BgColorMimeAnime` object holds a pointer to the vertex block and animates its colours.
2. **Every frame, the map render function (`0x37cf30`) records commands into a command list** (the same mechanism as the view matrix, [camera-code.md](camera-code.md)). It first runs an offscreen pass over the records at its `+0xbd70` (count at `+0xbd18`, 0x120 bytes each: each binds a target, draws a list of quads and clears a dirty flag at `+0x78`; probably the map's blended texture layers), then draws the map mesh. These records aren't the map objects, which are sprites drawn with the units (ticket 18, [camera-code.md](camera-code.md#map-objects)). For each group of the mesh (0x2c-byte records):
   1. Set blend and state, and bind the group's texture slot.
   2. Command 9, set vertex pointer: the address of the group's first vertex in the CPU copy (`0x1a05d0`).
   3. Command 0x24, draw: triangle list, vertex count (`0x1a0ce0`).

   The pointer and count come from the mesh descriptor in the pack, entirely through relative offsets:
   - vertex block = `desc + [desc+8]`, at `+0x20` from the D section;
   - groups at `desc + [desc+0x10]`;
   - per-group vertex counts at `desc + [desc+0x14]` (48-byte records, count first).
3. **The renderer** plays the list, copies the vertices into the render device's shared vertex ring (`+0x10b8`; Almorica's map sat at byte 0x15d9e90), and issues one non-indexed `Draw` per group from `0x59800`, stride 36. Both test maps draw in a single group: `Draw(0x146a)` on Golyat, `Draw(0x2652)` on Almorica.
4. **The CPU copy is live.** Adding 3 to every vertex's y in memory raised the whole Almorica terrain on the next frame, and taking it away restored it pixel for pixel (`t12-vtx2-*`).
   - There is no per-map GPU buffer to patch: the map's draw packet has no buffer of its own (`+0x68` is null) and points into the shared ring.
   - A global flag at `0xf2dd30` selects another path that binds prebuilt buffers instead; it was off.

## Hook points

Patterns from `tools/memscan/mkpattern.py`. Each matched once in the analysis copy's `.text` and once in the running game.

- **The map mesh's group draw.** `0x37d6aa` loads the vertex block, sets the vertex pointer, then calls the draw recorder at `0x37d6d6`. After that call, the mod can record its own pointer and draw for the same group, under the same texture and state.
  ```
  4D 63 46 08 4D 03 C6 41 8B 40 08 41 0F AF C5 41 8B 50 0C 49 03 C0 48 03 D0 48 8B CF E8 ?? ?? ?? ?? 44 8B 03 BA 03 00 00 00 48 8B CF E8 ?? ?? ?? ??
  ```
- **The map render function**, `0x37cf30` (once a frame, `rcx` = the BgManager render state, whose `+0xbd68` leads to the mesh list):
  ```
  40 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 20 FF FF FF 48 81 EC E0 01 00 00 48 C7 45 F0 FE FF FF FF 48 89 9C 24 30 02 00 00 48 8B 05 ?? ?? ?? ??
  ```
- **The cull-mode tables** (for a culling switch; not the recommended fix):
  ```
  0x46009  C7 45 07 01 00 00 00 C7 45 0B 03 00 00 00 C7 45 0F 02 00 00 00 0F B6 C9 8B 54 8D 07 89 96 E4 0E 00 00 41 83 E0 01 48 8D 0D ?? ?? ?? ??
  0x4674c  C7 45 C8 01 00 00 00 C7 45 CC 03 00 00 00 C7 45 D0 02 00 00 00 0F B6 48 1D 41 0F BA E0 08 73 1C 80 F9 02 B8 08 00 00 00
  0x5948e  C7 04 24 01 00 00 00 C7 44 24 04 03 00 00 00 C7 44 24 08 02 00 00 00 44 8B 04 84 44 89 81 E4 0E 00 00 4C 8D 05 ?? ?? ?? ??
  ```
- **Recorders** (no pattern made yet): set vertex pointer `0x1a05d0` (command 9), draw `0x1a0ce0` (command 0x24, `rcx` context, `edx` topology, `r8d` count).

## Recommendation for 13 and 14 (accepted as [ADR 0003](adr/0003-hidden-sides-generated-from-the-loaded-map.md))

Built in ticket 13: [hidden-sides-build.md](hidden-sides-build.md). The texture rule in point 4 turned out to need one more step there: each triangle of the atlas is painted on its own.

1. **One generator for both tickets.** Structures are cells of the same grid, so the castle backs and house backs come out of the same code as the step risers and map edges.
   - For every cell edge whose neighbour (or the ground off the map) is lower on the −x or −z side, build the missing face, from the neighbour's height up to the cell's top edge.
   - The new face closes the solid on the side facing the camera: the far face of a cube, or the back of a thick wall. It hides the reverse of the existing face behind it, so blocks and walls keep their thickness. The goal is never to show the back of a one-sided face.
   - Follow the top edge's actual corner heights, so the faces under sloped tops come out as trapezoids and gable ends.
   - 14 shrinks to the maps the grid doesn't cover (slopes in odd places, off-axis walls), plus any props.
2. **Built at runtime from the loaded mesh.**
   - Read the map's vertices through the same relative offsets the render function uses.
   - Build the new faces once per map.
   - Each frame, copy the source vertices' colours, so `BgColorMimeAnime` lighting carries over.
3. **Drawn by the game, at the group-draw hook.** After each group's draw, record one more vertex pointer and draw for that group's new faces. They then get the game's own shader, textures, lighting and depth.
   - Winding is chosen so that the new faces point −x/−z. Back-face culling then removes them in the Default View, which stays exactly as unmodded.
   - Nothing is written into the game's data.
4. **Textures from the opposite side of the same solid.** A new −x face takes the texture of the +x face that closes the same object on the other side. To find it, walk in +x through the cells that are at least as tall as the face's height band, up to the first +x riser covering that band.
   - For a single step, that's the cell's own opposite side.
   - For a thick castle wall, it's the wall's front, several cells away.
   - Its UVs are mirrored so the pattern runs the same way along the object.
   - If the walk finds no visible face, fall back to the nearest riser the Default View shows, so the plain-painted hidden ones aren't copied.
   - The mod ships no texture.
5. **Not chosen:**
   - *Culling off as the fix.* It shows the inside of the far face, so walls and blocks look like empty cardboard boxes, and it doesn't create the risers, edges or house walls.
   - *Relocating the vertex block.* The colour animation keeps its own pointer to the original block, so the new block's colours wouldn't animate.
   - *A Direct3D-level hook.* The map has no buffer of its own to recognise.

## Open questions

- **Walls in front of the battlefield.** Seen from behind, the castle hides much of Almorica once it's solid. 13 or a new ticket needs a decision: accept it, fade it, or cut away walls near the camera.
- **Off-axis walls.** Maps like `bg006_01` have walls at an angle; the generator needs a rule for them.
- **Map objects.** Answered in ticket 18: they are sprites, not geometry ([camera-code.md](camera-code.md#map-objects)). (Ticket 05's "props hold up from every side" was about trees and rocks modelled in the mesh.)
- **The rewritten vertex alpha.** What does the game put there? It matters for what new vertices should carry.
- **The prebuilt-buffer path.** When does the game take it (flag `0xf2dd30`)? A hook on the CPU path would miss it.

## How it was found

- **Files.** The map files were decrypted with gibbed's scheme and read with `bgmap.py`.
- **Map in memory.** `memscan find` on the map's name found the pack. `tools/memscan/peek.py` reads (and with `lift`, writes) vertex blocks in the running game.
- **Cull mode.** The D3D11 device and context globals sit next to `D3D11CreateDevice`'s caller (`0x8173c`: device `0xf6c4d8`, context `0xf6c500`). `RSSetState` (context slot 43) and `CreateRasterizerState` (device slot 22) are called in one place, a state block at render device `+0xee0`. Searching for writes to its cull field gave the three tables.
- **Draw path.**
  1. `trace.sh` on the context's `Draw` (slot 13) and `DrawIndexed` (slot 12) found the map's draw by its vertex count.
  2. A conditional breakpoint on the engine draw `0x59800` gave the draw packet (`GeometryCore`, no buffer of its own).
  3. A pointer search for the vertex block found the per-frame command list.
  4. A breakpoint on the draw recorder `0x1a0ce0` with `r8 == 0x2652` gave the map render function.
- **Dead end.** A `CreateBuffer` breakpoint while entering Almorica was set for the size of `bg009_01` (the wrong file) and never fired. It shows nothing either way.
