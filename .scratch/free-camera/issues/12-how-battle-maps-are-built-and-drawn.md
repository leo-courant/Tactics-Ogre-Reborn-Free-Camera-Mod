# 12: How battle maps are built and drawn

**What to build:** A research pass that tells us how to give every map solid Hidden Sides. Ticket 05 showed that, seen from behind, maps go see-through to the backdrop: many faces are missing, and some exist but have no texture (`docs/hidden-sides.md`). Before building the fix, find out:
- how a battle map is stored and drawn;
- which hidden faces are missing outright and which are only culled or untextured;
- where the mod could add faces and textures at runtime.

**Blocked by:** 05

**Status:** done (2026-11-27); recommendation recorded as ADR 0003

- [x] Map files: what one battle map is on disk, and how terrain, structures (walls, houses) and props (trees, crates) are split. Leads: `Data/bg/` holds about 396 files named like `bg000_01_c1_t00.dat`, `Data/bg/back` looks like the backdrops, and `Data/object/` holds 831 files.
- [x] Terrain: is it a tile grid with heights, from which side faces could be generated, or a free mesh?
- [x] Rendering: how map geometry reaches Direct3D 11, which vertex/index buffers and textures it uses, and in which draw calls.
- [x] Culling: draw a turned view (180°, Almorica) with back-face culling switched off. Do missing faces come back, and if so, how do they look?
- [x] Gaps: for each kind of gap seen in 05, decide whether it's absent geometry, a culled face or an untextured face:
  - step risers and cliffs;
  - map outer edges;
  - castle walls;
  - house backs.
- [x] Hook points: where the mod could add geometry and pick textures at load time or draw time, with byte patterns as in ticket 04.
- [x] Recommendation for 13 and 14 on how to build Hidden Sides. Recorded as ADR 0003 once the user agrees.

## Constraint

The mod ships no game code or data (ADR 0001, ticket 11). New faces and their textures must be made at runtime from what the game has loaded, for example by reusing a neighbouring face's texture. Shipping edited map or texture files is out, unless the user decides otherwise in an ADR.

## Answer (2026-11-27)

Full write-up: `docs/battle-maps.md`. In short:

- **Map files.** One encrypted zip per map holds a `pakd` pack: the map (cell records, one mesh, texture atlases) plus texture sets for the numbered map objects. Golyat is `bg000_01_c1_t00`, the Almorica gates `bg003_01_c0_t00`. `tools/mapfile/` decrypts and reads them.
- **Terrain.** A grid of cells, each a flat or 3-step sloped top. Castle walls and houses are tall cells of the same grid, not separate models.
- **Gaps.** The maps contain only faces pointing up, +x and +z. Every −x/−z riser and outer edge is absent: 0.9% of that area exists across all 394 files. Castle walls are one-sided, so they are culled from behind, and their backs are absent too. House back walls are absent. The flat olive risers are textured faces with plain paint.
- **Culling.** Off (three immediate tables): the Default View is unchanged, the castle walls reappear only as the reverse of their front faces (hollow, like empty boxes), and Golyat barely changes.
- **Rendering.** Each frame the map render function (`0x37cf30`) records a vertex pointer into the CPU copy of the mesh plus a draw per group. The renderer copies the vertices into a shared vertex ring and calls `Draw`. Edits to the CPU copy show up on the next frame.
- **Hook points.** The group draw at `0x37d6aa`, the render function `0x37cf30`, the cull tables; patterns in the doc.
- **Recommendation.** One runtime generator for 13 and 14. It builds the missing −x/−z faces from the loaded mesh's height grid, closes each solid on its far side (keeping cells and thick walls solid, never showing a face's reverse), textures each new face from the face on the opposite side of the same solid, mirrored, and records them as an extra draw after each group's draw. The Default View stays unchanged through back-face culling. Waiting on the user to agree, then ADR 0003.

## Comments

- 2026-11-27, user: culling off shows the other side of a face that belongs to a larger object, so a thick castle wall loses its thickness and looks like an empty cardboard box. Hidden Sides must be the opposite face of the cube, or of the thick object the face belongs to. This is now in the recommendation (`docs/battle-maps.md`) and the glossary.
- 2026-11-27, user: castle backs use a plainer stretch of the front wall, and this may need doing for every map. Agreed to try the recommendation: `docs/adr/0003-hidden-sides-generated-from-the-loaded-map.md`. Whether solid walls may hide the battlefield from behind is still open, for ticket 13.
