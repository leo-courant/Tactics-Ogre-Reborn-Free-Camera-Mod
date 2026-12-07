# How the mod builds Hidden Sides

How the mod fills the maps' missing faces, as decided in [ADR 0003](adr/0003-hidden-sides-generated-from-the-loaded-map.md) and built in ticket 13 (2026-11-27). Ticket 16 (2026-11-28) changed which tile a piece copies (step 8) and how it is lit (step 9). Ticket 14 (2026-11-28) keeps a castle front's gate, banner and carvings off its back (step 8, "Structures"). Code: `mod/src/hidden_sides.c` (the generator, platform-neutral) and `mod/src/hidden_sides_hook.c` (the hook in the game). Why the faces are missing: [battle-maps.md](battle-maps.md).

## The generator

It reads only the map mesh: a triangle list of 36-byte vertices. It doesn't use the cell records or the height grid, so sloped tops, roofs and odd geometry follow from the same rule.

1. **Top surface.** Every triangle whose normal has y above 0.3 is part of the top: flat cells, 3-step slopes and roof slopes.
2. **Candidate planes.** For each axis (x, then z), the top can only break where a top triangle has an edge running along the other axis. Those a-values are the candidate planes: whole cells on grid maps, plus chimneys and similar small boxes.
3. **Stretches.** Along each plane, the line is cut at every whole cell and wherever a top triangle crosses it. Over each stretch, the top just past the plane on the +a side is the solid (U), and the top just before it is its neighbour (L). With no neighbour top (off the map, or a hole), L is the mesh's lowest point. Where U is above L, the solid needs a face pointing −a.
   - **Overhangs (ticket 25).** On the town maps a roof's overhang or a chimney reaches up to a cell past the map's −x or −z edge. Across a whole cell line, a cell that tops don't cover all of (9 points checked) counts as no top, so the edge wall under the overhang still goes down to the ground. Before, the overhang counted as the house running on past the edge, and `bg000_02` had a slot through the map from top to bottom.
   - **Past the edge (ticket 31).** The grid's border columns and rows in which no cell is covered whole are past the map's edge: only an overhang reaches there. Across a whole cell line, nothing is built whose solid side lies there. Before, a hip roof's end a cell past the −x edge (`bg000_0C`) dropped to nothing, and a wall stood out of the map under it, from the ground to the roof. Off-grid lines, such as a chimney's sides past the edge, are kept.
   - **Read inside the stretch (ticket 27).** U and L are read 0.01 inside each end of a stretch (was 0.001, the same as the step off the plane). A 45° top edge crossing the plane at a stretch's end ran exactly through the old sample point, so U jumped to the roof at one end: a thin wall spiked up from the ground, the "posts" behind `bg000_0B`'s and `bg000_07`'s houses.
   - **Eaves (ticket 27).** Across a whole cell line the top can run on level, yet end less than a cell further along a diagonal outline: the sawtooth of gables at the end of a row of houses (`bg000_0B`, `bg000_10`), a hip's end. Planes run along x or z only, so nothing closed the house there and its back stood open to the sky. Where U equals L on a whole cell line, the top is followed back from the line in sixteenths of a cell; if it falls by more than a roof's slope (0.25) before the next line, and not at the same distance 0.2 to either side (an outline along the line has its own plane), the roof past the line is eaves. The wall then stands flush on the line, down to the top under the eaves, and the roof's teeth overhang it. These are ordinary tiles, painted in the editor like any other. A first version ran walls along the diagonal edges themselves; the user turned it down ("spiky, and diagonal, as opposed to being flush").
4. **Pieces.** That face is cut at every whole height step, because the map's side faces are painted one cell by one step.
5. **Source face.** Each piece takes its texture from the face that closes the same solid on the other side: the nearest existing +a face beyond the plane that covers the piece's centre. For a step that's the step's own front. For the Almorica castle it's the castle front, three cells away. For the map's −x edge it's usually the +x edge across the map.
   - **Partly covered (ticket 26).** The face behind can cover only part of a piece: a chimney or a dormer standing in front of the house's wall, its outline cutting through the piece. The piece used to keep only the part with that face behind it, which left a hole the chimney's shape (`bg000_05`: the wall over a chimney open to the sky). The rest now takes the next face further back. Where there is none (a gable sloping away), it is laid over a whole tile, as a piece with no source of its own is. A piece the faces behind cover whole is unchanged.
6. **No source: a borrowed tile (ticket 29).** A piece with no +a face behind it is still built, with a borrowed tile: the best match for its edges (step 8), or else the nearest riser. Golyat's gable tips are such pieces.
   - **Thin boards (ticket 33).** Except under a board: a +a face stands within 0.3 beyond the plane, and past it the top is below the piece. Some props are cut-outs modelled on a +x and a +z face, their outline traced by triangles: the guillotine on `bg214_01`'s block (first taken for a gallows) is a sixth of a cell thick under a strip of top. A borrowed tile filled the whole rectangle under that strip, a tall slab standing behind the cut-out. Those pieces are dropped.
   - **Boards from both sides (ticket 33).** Turned, the board facing away was culled, so only one face of the gallows showed. Every +a triangle with no solid behind it (0.3 behind the face the top is below it, or there is none) is drawn again facing −a, in place, with its own texture and colours: 50 map files, 2,968 triangles (gallows, railings, thin props). These have no tile of the editor's (the generator records kind 0, written as `#`), so edits and light levelling skip them; they are marked by a trace of the other axis in their normal.
7. **Texture.** The atlas paints each triangle on its own: the two triangles of one riser quad map to unrelated, sheared places in the atlas. So a piece is cut along its source face's own triangles, and each part takes the UVs of its source triangle at the same (s, height). The pattern runs on unbroken from tile to tile. Seen from behind, it's the front's pattern mirrored.
8. **Edge paint (ticket 16).** The artists paint each riser tile (one cell by one step) for where it sits:
   - its top tile with the edge of the top above it: a grass overhang, or the side of a pool of water;
   - its bottom tile with what it stands on: a water line, a grass fringe.

   A far-side tile can carry edges the new piece doesn't have, such as the water's side halfway up a cliff, or a water line on dry ground.
   - **Telling materials apart.** Each map's atlas keeps one top material per column, 1/16 of its width (water in one, grass in another; which column varies by map). So a top's material is its atlas column. Every tile is tagged with the material of its top edge and of its bottom edge, or none for a tile in between. A foot on nothing (off the map, a hole) counts as none: map edges are plain to the bottom.
   - **Misfits.** A piece wants the edges of its own place: the solid's top above its upper edge, the top in front of its foot. Wrong paint (water where there's none, or another material) costs 4; a missing edge costs 1. A piece whose far-side tile costs 4 or more is a misfit.
   - **Re-sourcing.** A misfit takes the best whole tile within 6 cells along the face, laid over that tile's own cell and step. The search matches the top edge only: tiles with the right foot paint are often a house's ground floor. Among equals it prefers:
     1. the far-side tile's own face, so a cliff stays the same cliff;
     2. then the map's outer edge at that point, the side of the map's earth;
     3. then any wall;
     4. then the nearest.
   - **Earth below the solid's own wall** (user's review, 2026-11-28: "for most things you would put dirt"). The far side below a certain height is not this solid's wall, so the generator walks each column's far side from its top downward:
     - It follows steps that drop straight from one another, through a top that dips and rises back up to the face's top, like a tower's notches. The face's top is the highest of its column and the columns either side.
     - It stops at the first face with plain tiles: the solid's own wall (the castle front, a tall riser). That wall reaches down to its foot.
     - It also stops at a face that rises above the new face's top (something taller standing further back), or at a structure's face. A structure's face is one under a sloped roof or a top material the map's outer edges never stand under: Golyat's houses.
     - With no wall of its own found, only the top step keeps its far side.
     - Below that floor a piece is earth: a plain tile of the map's outer edge at that point (Golyat's dirt and stone, Almorica's plain stone), wrapped. Only the top edge's paint is matched.
     - So the cliffs under Golyat's grass are dirt with no house windows, and Almorica's castle back is castle wall down to the battlefield's height, then plain stone.
   - **Structures.** A structure's face is used only for a new face that is itself under a structure's top. A structure is a house or a castle (ticket 14):
     - **House:** under a sloped roof, or under a material that slopes somewhere else on the map (a roof's tiles where they lie flat). Its back mirrors its front, windows included (user's decision, 2026-11-28).
     - **Castle:** any other structure; its top is flat stone. Its back takes only its front's plain masonry.
   - **Plain masonry (ticket 14).** The atlas paints plain stretches of masonry, rock or earth once and reuses them across many tiles. A gate, a banner, a carving or a crack is painted once, for its one place. So each stock triangle is tagged with how many triangles share its texture patch (its three UVs, to a quarter texel; one hash pass). A tile is **generic** if both its triangles' patches are used at least 3 times.
     - A castle-back piece whose far-side tile isn't generic takes the nearest generic tile of the same front (the same plane, within 6 cells), painted for both its edges, preferring the most reused. A plain one is wrapped down the wall from the front's generic tiles only, so the gate doesn't come back lower down.
     - The threshold is 3, not 2: some carvings are painted twice, on two neighbouring tiles of one wall (a teal ornament on `bg111_07`). The two towers of Almorica share their windows, so those go too.
     - A front with no generic tile near (every tile painted once, as on the `bg021` maps' parapets) keeps its mirror, as ticket 16 drew it.
     - Only those pieces change. Misfits and earth are chosen exactly as before (`hstest ... t16` reproduces ticket 16's textures; the geometry fixes of tickets 26 and 29 apply in every mode).
     - The torches' glow on Almorica's front is in its vertex colours (the near light of step 9 already keeps that off the back) and in the braziers' halo sprites. The sprites are drawn through walls, so they still show on the back: ticket 21.
   - **Wrapping.** A plain tile on a tall face would repeat one tile down the wall. Instead, the piece takes that face's run of plain tiles, wrapped downward as a texture repeats.
   - **Inset.** A piece laid over another tile samples that tile right up to its edge, and texture filtering then picks up a sliver of whatever the atlas paints next to it: a light hairline between rows (seen in the game). Its UVs are pulled 5% towards the tile's centre, about a texel.
   - Pieces with no source of their own (step 6) use the same search before falling back to the nearest riser.
9. **Colour (ticket 16).** A new vertex is lit where it stands, at its far side's level. The far side's own shadows belong to another place: copied, they made dark blotches across Golyat's walls.
   - It blends the solid's own top at the face's upper edge with the top in front of its foot, by height. Alpha, which the game rewrites with something that tracks height, follows the same blend.
   - RGB is darkened by how much darker the map's sides are than its tops (the baked light comes from one side): from 0.76 (Golyat's −x faces) to 1.0 (Almorica's −z faces).
   - That alone came out too bright in the game wherever the top is sunlit and the walls aren't (Almorica's castle back), and at map edges nothing darkens it towards the foot. So each new wall (one plane) is then levelled, height step by height step, to the mean brightness its far side gave it there. Blotches along the wall go, while its level and its darkening towards the foot stay.
   - Where there is no top above, it keeps its far side's colours.
   - **Dark tops (ticket 32).** Dungeon and cave maps paint the tops of their rim walls and towers black, while the walls themselves are lit. Lit from such a top, a new wall came out black (36 files, `bg175_06`'s towers among them), and levelling can't raise a colour of 0. A vertex whose near light is under a quarter of its far light keeps its far side's colours, and is left out of its row's levelling.
   - The blend is redone every frame, so the game's colour animation (`BgColorMimeAnime`) carries over; the levelling factor is fixed at build.
10. **Winding.** New triangles are wound like the map's own side faces, with their normal pointing −a. Back-face culling therefore hides them from the stock camera, and Yaw 0 draws exactly what the stock game draws.

11. **The user's edits (ticket 19).** `hs_build_edited` applies a map's painted tiles (`mod/edits/`, format in [tools/editor/README.md](../tools/editor/README.md)) after step 8 and before the light levelling: each edited tile is cut again along the tile it should show, a side or top of the map, or a rectangle of the atlas. Without edits the output is unchanged byte for byte.

12. **A floating map's base (ticket 34, round 8, built into the mod 2026-12-07).** A map that floats over the sky (`hs_faces.floating`: the 13 maps `bg111_01` to `_13`, `bg022_01` and `bg021_05`; also `bg206_01`, a story room the mod leaves as the game draws it) gets a flat base under each island, closed on all four sides, depth included. Everything else stays as above; ground maps are unchanged byte for byte (all 394 map files checked).
    - **Two views.** The base needs faces pointing +x and +z (front faces) and lids, which the stock camera would see, and it stands in front of some of the game's own triangles (rock points under the old fringe, see-through tiles). So `hs_build_full` returns two sets: `v`, every new face, which a turned view draws, with the game's triangles `hidden` names left out; and `v0`, the new faces without the front faces and lids, which the Default View draws with the game's mesh whole. Yaw 0 is therefore still the stock picture. On a map that doesn't float `v0` is `v`.
    - **The cut-out mask.** Telling see-through tiles from solid ones needs the atlas's alpha, which the mod can't read in the game. `tools/editor/meshes.py export` (run by `make install` and `tools/package.sh`) writes `cutout-COUNT-SUM.bin` for each floating mesh: a bit a texel (`hidden_sides.h`, `HS_CUTOUT_BYTES`). Without it the base is still built, rougher, and the log says so.
    - **Where the rule comes from:** the user's review of rounds 1 to 8 in the ticket (`.scratch/free-camera/issues/34-floating-bases-open-under-the-fringe.md`); round 8's prototype is `analysis/ticket34/r8/src/hidden_sides.c`. The mod's generator gives its output byte for byte on all 16 maps.
    - **Speed.** 0.03 to 1.1 s a map offline (`bg111_12` the slowest), so the hook builds every map on a worker thread (below). The main costs left are `stock_covers` and `cg_hit` (half and a quarter of the time on `bg111_12`).

The output is sorted by source vertex, so each group of the mesh draws the new faces whose texture it holds as one contiguous run.

### Numbers

| Map | Pieces | Borrowed texture | Dropped | Misfits re-sourced (ticket 16) | Build time (offline, no sanitisers) |
|---|---|---|---|---|---|
| Almorica gates (`bg003_01_c0_t00`) | 849, every missing riser cell-step | 0 | 0 | 154; 228 earth | 9 ms |
| Golyat (`bg000_01_c1_t00`) | 387 | 12 | 5 | 127; 184 earth | 6 ms |
| All 394 files (offline) | 372,637 | 7,772 | 20,211 | 51,673 of 51,709 misfits; 149,424 pieces earth | slowest 46 ms (`bg300_50`) |

Ticket 14 (castle backs, offline): Almorica 223 one-off front tiles replaced by plain masonry, build 9.6 ms; Golyat 1 (a low cobblestone step), its houses unchanged. All 398 files: 1,540 of 3,510 one-off tiles replaced, on 144 maps; the other 1,970 sit on fronts with no plain masonry near and keep their mirror. In the game, Almorica builds in 8.2 ms.

In the game (ticket 16): Golyat 3.2 ms (384 pieces, 240 re-sourced), Almorica 6.2 ms; ticket 13's build took 2.9 and 5.3 ms there. It runs once per map.

## The hook

The map render function records, for each group of the mesh, a set-vertex-pointer command into the CPU copy of the mesh, then a draw. The mod redirects that draw call (pattern `GROUP_DRAW_PATTERN` in `hidden_sides_hook.c`, RVA `0x37d6d6` in the analysis copy) through a jump placed within ±2 GB of the exe, to a stub in the DLL.
- **The stub** saves r14 (the mesh descriptor) and r13d (the group's first vertex), then jumps to the C hook.
- **The C hook** records the game's draw, then one more vertex pointer and draw for that group's new faces, under the group's own texture, shader and state.
  - The set-vertex-pointer and draw recorders come from the two calls inside the pattern.
  - On the mesh's first group, the hook finds or builds that mesh's Hidden Sides and refreshes their colours.
  - Meshes are told apart by their vertex block's address, vertex count and a hash of 64 sampled positions.
  - Up to 8 meshes are kept. One is freed only after 10 s unused, because the renderer may still be reading a command list that points into it.

- **A worker thread (ticket 34).** A mesh seen for the first time is copied, and a thread at below-normal priority builds its Hidden Sides from the copy while the game draws the map as it is; they appear when the build is done (a few ms on a ground map, up to about a second on a floating one, during the map's fade-in). One build at a time: the generator keeps scratch in statics.
- **The two views (ticket 34).** On a turned view (any Yaw Offset but 0, mid-turn included) the hook draws each group of a floating map without the triangles `hs_faces.hidden` names, packed into a copy, then the group's part of `v`. At Yaw 0 it draws the group whole, then its part of `v0`.
- **Colours** are re-lit only when the game has changed the mesh's colours, the view or the `hs.py` mode. The log gives the cost once per view per map (`over 600 frames, new faces re-lit on N, X ms a frame`).
- **The vertex ring.** The game copies each draw's vertices into a ring buffer (its size is in the log, `vertex ring ... bytes`). A floating map's turned view draws up to 303k new vertices (`bg111_12`, 10.9 MB), so the hook draws them in pieces of at most an eighth of the ring.
- **The game's frame allocator (ticket 34).** When the game replays its draws, it merges a draw into the one before it if they're the same kind (a triangle list after a triangle list). The merge copies both into a new buffer from a per-frame allocator of 17 MB (exe `0x14018b280`; the allocator is `[0x140f6c030]+0x1d8`, double-buffered). The old copy stays in use until the frame ends, so k pieces cost k growing copies, and an allocation that fails is written to anyway. That crashed `bg111_05` at its first Quarter Turn (`memcpy` to NULL, from exe `0x18b363`). So before each piece of a draw of 16384 vertices or more, the hook records an empty line-strip draw (`draw(cmd, 2, 0)`), which is another kind and breaks the chain; the cost is then linear. A turned view whose new faces exceed 12 MB (`FRAME_BUDGET`) is drawn as at Yaw 0 (`v0`, the game's mesh whole) with a log line. None of the 16 floating maps reaches it: `bg111_12` has the most, at 10.9 MB. Measured on `bg111_05`: 1.6 MB a frame stock, 3.5 MB at Yaw 0, 11.1 to 11.5 MB on a turned view.

Story rooms (ticket 40) get no Hidden Sides: the game draws them as it does without the mod.

**Not covered:** the prebuilt-buffer path (global flag at RVA `0xf2dd30`, off in every Battle seen) skips the hooked call, so maps drawn that way get no Hidden Sides. Nothing breaks.

## Testing it

- **Offline:**
  - `tools/hstest/run.sh [MAP.dat ...]` builds the generator natively with AddressSanitizer and UBSan. It runs it on the given maps (default: the two test maps) and prints one line of stats per map. `hstest VERTS NEW t16|t13|farlight` writes ticket 16's textures (castle backs mirror their whole front) or ticket 13's, or today's textures with the far side's light. The geometry fixes of tickets 26 and 29 apply in every mode, so these are no longer those tickets' output byte for byte.
  - `tools/hstest/render.c` (build it into `analysis/hstest/render`) draws a mesh with or without its new faces from any Yaw, with the game's culling.
    - Untextured by default; new faces are tinted magenta with `tint`. With `cat` and new faces from an `HS_DEBUG` build of hstest, each piece is coloured by how it got its tile (grey kept, blue re-sourced, brown earth, green a castle's plain masonry in place of a one-off tile). `PICK=X,Y` prints which triangle and UV a pixel shows.
    - Given the map's atlas (`tools/hstest/atlas.py MAP.dat OUT.rgba`, which needs Pillow), it textures every face, lit by its vertex colours. Optional arguments zoom in on a map point. The light is a guess (texel × colour / 128), so judge brightness in the game.
  - Dumps and renders stay in `analysis/hstest/` (gitignored).
  - Build offline tools for baseline x86-64 (`-mcpu=baseline`), as the DLL is. A native build uses this CPU's FMA, which rounds a few clips differently: offline counts then differ slightly from the game's log (387 pieces at Golyat against 384). That was once read as the game loading a different mesh; it doesn't. The game's mesh is the file's, positions, normals and UVs byte for byte; only the colours differ, because the game animates them (checked at Almorica, ticket 19).
  - **The editor** (ticket 19): `tools/editor/run.sh`, then open `http://127.0.0.1:8765/`. It shows any map with its Hidden Sides in 3D, textured and turnable, with the game's culling, and it is the way to look at maps and paint them from now on ([tools/editor/README.md](../tools/editor/README.md)). It runs the same generator through `tools/hstest`; its decoded data is cached in `analysis/editor/` (gitignored).
- **In the game:**
  - `tools/memscan/hs.py off|on|t16|t13|farlight` sets an analysis switch in the running mod. It finds the switch from the address in the mod log. `t16` brings back ticket 16's castle backs, `t13` ticket 13's textures and light, and `farlight` only its light. Before/after captures can then come from one session and one camera. Changing textures rebuilds the map's faces (a few ms).
  - `tools/memscan/turn.py look X Z` frames a map before turning.

## Known limits

- **Floating maps** (e.g. `bg022_01`, a platform over the void with rock pillars hanging below): ticket 29 hung every new wall down to the map's lowest point (user's choice, 2026-11-28: no gaps, on every map). On a floating map ticket 34 replaces that with a flat base per island (step 12); ground maps keep it.
- **Off-axis walls** (e.g. `bg006_01`) get no new faces. Their planes aren't along x or z.
- **Floating bases** are built (ticket 34, step 12), but the editor can't paint them yet: the edits format names only −x and −z tiles, and the base's pieces are cut at the islands' own planes. Ticket 48.
- **House backs** (Golyat): the back roof slopes run down to the map edge in the mesh itself, so a house seen from behind is still a long roof over the closed edge.
- **Castle or house is a guess from the top's material.** Water or a floor whose material the outer edges never stand under counts as a structure, and as a castle unless it slopes somewhere. The plain-masonry rule then applies to its walls; on the maps checked that changed little, because it only swaps one-off tiles for others of the same wall. The user finishes each map by hand in an editor (ticket 19).
- **Painted story rooms** (the 38 `bg2xx` files and `bg009_03`): the game draws them from a painted picture, not from the atlas the generator, the offline render and the editor use ([battle-maps.md](battle-maps.md), "Painted story rooms"). Their Hidden Sides are built all the same, but the mod never turns the view there, and offline pictures of them don't show what the game shows. Ticket 39.
- **Brazier halos show through walls:** the glow sprites of Almorica's braziers are drawn over the castle back. Ticket 21.
- **Edge paint is judged by material only.** Two tops in the same atlas column count as the same material. A map that keeps two materials in one column, or draws in several groups with different atlases, may let a wrong edge through.
- **Re-sourced tiles break the far side's pattern.** A misfit piece's tile no longer continues its neighbours' pattern, and a wrapped wall repeats.
- **House backs mirror their front:** Golyat's house backs show the house's windows, under the roof only (user's decision, ticket 14). Under Golyat's houses a few window tiles remain in the cliff.
- **Terrain is told by material:** the ground's materials are the tops the outer +x and +z edges stand under. A map whose structure stands on those edges, or whose ground uses a material found nowhere on them, would be misjudged.
- **Walls in front of the battlefield are accepted:** from behind, a solid castle hides the fight (user's decision, ticket 13).
