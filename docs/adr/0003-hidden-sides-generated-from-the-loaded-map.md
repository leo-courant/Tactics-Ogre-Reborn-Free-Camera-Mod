# Hidden Sides are built at runtime from the loaded map and drawn by the game

Battle maps contain only the faces the Default View sees: cell tops and the sides facing +x and +z ([battle-maps.md](../battle-maps.md)). Castles and houses are tall cells of the same grid. So the mod builds every missing −x/−z face itself, for every map, from the map mesh the game has loaded.

Each new face closes its solid on the far side: the far face of a cell, or the back of a thick wall. It is never the reverse of an existing face. It takes its texture from the face on the opposite side of the same solid. The game draws the new faces itself: an extra draw recorded right after each group of the map (hook at RVA `0x37d6aa` in the current build).

Accepted 2026-11-27 to be tried in ticket 13. The user agreed to try it. Tried the same day: it works on both test maps, and Yaw 0 stays unchanged ([hidden-sides-build.md](../hidden-sides-build.md)). One detail changed. The atlas paints every triangle on its own, so a new face is cut along its source face's triangles and borrows each one's UVs.

## Considered options

- **Culling off:** rejected. It shows the inside of each wall's far face, so walls look like empty cardboard boxes. It also creates none of the missing risers, edges or house walls.
- **Shipping edited map files:** rejected by ADR 0001. The mod ships no game data.
- **Moving the map's vertex block to a larger copy:** rejected. The game's colour animation keeps a pointer to the original block, so the copy would lose the lighting animation.
- **A Direct3D 11 hook:** rejected. The map has no vertex buffer of its own to recognise: it is copied into a shared buffer every frame.

## Consequences

- **The new faces point away from the stock camera.** Back-face culling hides them in the Default View, so a Yaw Offset of zero looks exactly as unmodded.
- **Textures are only borrowed.** A new face copies UVs from an existing face, mirrored so the pattern runs the same way. Its vertex colours are copied every frame so the game's lighting carries over. The mod ships no texture.
- **Plain stretches for structure backs (user's choice).** The back of a castle wall uses a plain stretch of the front wall, not the front's features (windows, gate, banner) mirrored.
  - The mod should pick plain stretches by itself first, for example by reading how busy the texture is in the atlas the game keeps in memory.
  - Where that fails, a small per-map table in the mod names the source faces. It holds coordinates only, which is the mod's own data, not the game's.
  - Expect to check every map, not just the test maps.
  - Built in ticket 14 (2026-11-28) without reading the atlas: a plain stretch is a tile whose texture patch the map reuses ([hidden-sides-build.md](../hidden-sides-build.md), step 8). House backs mirror their front instead (user's decision). The user then finishes every map by hand in a paint editor whose edits are such a table (ticket 19).
- **Not settled here:**
  - Once solid, tall structures hide the battlefield from behind (Almorica at 180°). Decided in ticket 13 (user, 2026-11-27): **accept**. Walls block the view as solid walls do; the player turns or uses a Bird's-eye View. Revisit after ticket 14.
  - Maps with walls off the grid's axes (a few, e.g. `bg006_01`) need their own rule.
