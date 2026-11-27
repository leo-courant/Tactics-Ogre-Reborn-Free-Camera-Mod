# 12: How battle maps are built and drawn

**What to build:** A research pass that tells us how to give every map solid Hidden Sides. Ticket 05 showed that, seen from behind, maps go see-through to the backdrop: many faces are missing, and some exist but have no texture (`docs/hidden-sides.md`). Before building the fix, find out:
- how a battle map is stored and drawn;
- which hidden faces are missing outright and which are only culled or untextured;
- where the mod could add faces and textures at runtime.

**Blocked by:** 05

**Status:** ready-for-agent

- [ ] Map files: what one battle map is on disk, and how terrain, structures (walls, houses) and props (trees, crates) are split. Leads: `Data/bg/` holds about 396 files named like `bg000_01_c1_t00.dat`, `Data/bg/back` looks like the backdrops, and `Data/object/` holds 831 files.
- [ ] Terrain: is it a tile grid with heights, from which side faces could be generated, or a free mesh?
- [ ] Rendering: how map geometry reaches Direct3D 11, which vertex/index buffers and textures it uses, and in which draw calls.
- [ ] Culling: draw a turned view (180°, Almorica) with back-face culling switched off. Do missing faces come back, and if so, how do they look?
- [ ] Gaps: for each kind of gap seen in 05, decide whether it's absent geometry, a culled face or an untextured face:
  - step risers and cliffs;
  - map outer edges;
  - castle walls;
  - house backs.
- [ ] Hook points: where the mod could add geometry and pick textures at load time or draw time, with byte patterns as in ticket 04.
- [ ] Recommendation for 13 and 14 on how to build Hidden Sides. Recorded as ADR 0003 once the user agrees.

## Constraint

The mod ships no game code or data (ADR 0001, ticket 11). New faces and their textures must be made at runtime from what the game has loaded, for example by reusing a neighbouring face's texture. Shipping edited map or texture files is out, unless the user decides otherwise in an ADR.
