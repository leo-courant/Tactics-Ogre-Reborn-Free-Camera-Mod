# How the mod builds Hidden Sides

How the mod fills the maps' missing faces, as decided in [ADR 0003](adr/0003-hidden-sides-generated-from-the-loaded-map.md) and built in ticket 13 (2026-11-27). Code: `mod/src/hidden_sides.c` (the generator, platform-neutral) and `mod/src/hidden_sides_hook.c` (the hook in the game). Why the faces are missing: [battle-maps.md](battle-maps.md).

## The generator

It reads only the map mesh: a triangle list of 36-byte vertices. It doesn't use the cell records or the height grid, so sloped tops, roofs and odd geometry follow from the same rule.

1. **Top surface.** Every triangle whose normal has y above 0.3 is part of the top: flat cells, 3-step slopes and roof slopes.
2. **Candidate planes.** For each axis (x, then z), the top can only break where a top triangle has an edge running along the other axis. Those a-values are the candidate planes: whole cells on grid maps, plus chimneys and similar small boxes.
3. **Stretches.** Along each plane, the line is cut at every whole cell and wherever a top triangle crosses it. Over each stretch, the top just past the plane on the +a side is the solid (U), and the top just before it is its neighbour (L). With no neighbour top (off the map, or a hole), L is the mesh's lowest point. Where U is above L, the solid needs a face pointing −a.
4. **Pieces.** That face is cut at every whole height step, because the map's side faces are painted one cell by one step.
5. **Source face.** Each piece takes its texture from the face that closes the same solid on the other side: the nearest existing +a face beyond the plane that covers the piece's centre. For a step that's the step's own front. For the Almorica castle it's the castle front, three cells away. For the map's −x edge it's usually the +x edge across the map.
6. **No source, no face.** A piece with no +a face behind it is dropped: nothing shows the solid reaches that deep. This stops the void floor of interior maps (e.g. `bg112_01`) growing skirts. A piece is kept if a piece below it in the same stretch had a source, because the solid is clearly there. Golyat's gable tips are such pieces; they borrow the nearest riser's texture.
7. **Texture.** The atlas paints each triangle on its own: the two triangles of one riser quad map to unrelated, sheared places in the atlas. So a piece is cut along its source face's own triangles, and each part takes the UVs of its source triangle at the same (s, height). The pattern runs on unbroken from tile to tile. Seen from behind, it's the front's pattern mirrored.
8. **Colour.** Each new vertex blends its source triangle's three vertex colours (alpha included). The blend is redone every frame, so the game's colour animation (`BgColorMimeAnime`) carries over.
9. **Winding.** New triangles are wound like the map's own side faces, with their normal pointing −a. Back-face culling therefore hides them from the stock camera, and Yaw 0 draws exactly what the stock game draws.

The output is sorted by source vertex, so each group of the mesh draws the new faces whose texture it holds as one contiguous run.

### Numbers

| Map | Pieces | Borrowed texture | Dropped | Build time in the game |
|---|---|---|---|---|
| Almorica gates (`bg003_01_c0_t00`) | 849, every missing riser cell-step | 0 | 0 | 2–4 ms |
| Golyat (`bg000_01_c1_t00`) | 384 | 9 | 7 | 2 ms |
| All 394 files (offline) | 372,637 | 7,772 | 20,211 | slowest 61 ms |

## The hook

The map render function records, for each group of the mesh, a set-vertex-pointer command into the CPU copy of the mesh, then a draw. The mod redirects that draw call (pattern `GROUP_DRAW_PATTERN` in `hidden_sides_hook.c`, RVA `0x37d6d6` in the analysis copy) through a jump placed within ±2 GB of the exe, to a stub in the DLL.
- **The stub** saves r14 (the mesh descriptor) and r13d (the group's first vertex), then jumps to the C hook.
- **The C hook** records the game's draw, then one more vertex pointer and draw for that group's new faces, under the group's own texture, shader and state.
  - The set-vertex-pointer and draw recorders come from the two calls inside the pattern.
  - On the mesh's first group, the hook finds or builds that mesh's Hidden Sides and refreshes their colours.
  - Meshes are told apart by their vertex block's address, vertex count and a hash of 64 sampled positions.
  - Up to 8 meshes are kept. One is freed only after 10 s unused, because the renderer may still be reading a command list that points into it.

Story-scene maps go through the same path and get Hidden Sides too.

**Not covered:** the prebuilt-buffer path (global flag at RVA `0xf2dd30`, off in every Battle seen) skips the hooked call, so maps drawn that way get no Hidden Sides. Nothing breaks.

## Testing it

- **Offline:**
  - `tools/hstest/run.sh [MAP.dat ...]` builds the generator natively with AddressSanitizer and UBSan. It runs it on the given maps (default: the two test maps) and prints one line of stats per map.
  - `analysis/hstest/render` draws a mesh with or without its new faces from any Yaw, untextured, with the game's culling. New faces are tinted magenta with `tint`.
  - Dumps and renders stay in `analysis/hstest/` (gitignored).
- **In the game:**
  - `tools/memscan/hs.py off|on` flips an analysis switch in the running mod. It finds the switch from the address in the mod log. Before/after captures can then come from one session and one camera.
  - `tools/memscan/turn.py look X Z` frames a map before turning.

## Known limits

- **Floating maps** (e.g. `bg022_01`, a platform over the void with rock pillars hanging below): the edges hang down as far as the far side's columns reach, so the skirt is ragged.
- **Off-axis walls** (e.g. `bg006_01`) get no new faces. Their planes aren't along x or z.
- **House backs** (Golyat): the back roof slopes run down to the map edge in the mesh itself, so a house seen from behind is still a long roof over the closed edge. Ticket 14.
- **Structure backs copy the front:** gate, banner and torch glow included. ADR 0003 asks for plain stretches: ticket 14.
- **Far-side painting carries over:** a face whose far side stands in water gets a water strip at its foot, and one whose far side is in shadow comes out dark. Ticket 16.
- **Walls in front of the battlefield are accepted:** from behind, a solid castle hides the fight (user's decision, ticket 13).
