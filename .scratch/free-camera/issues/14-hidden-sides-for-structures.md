# 14: Hidden Sides for structures

**What to build:** Buildings, walls and other structures look solid from every Yaw Offset. The Almorica castle back reads as the back of a castle wall, not a copy of its front: no second gate, no torches, no banner. House backs look like house backs. The approach comes from 12 and 16 (below). Props (crates, barrels) are ticket 18.

**Blocked by:** 16 (the generator's tile roles: edge paint, earth, structures)

**Status:** ready-for-agent (2026-11-28): the user answered the open questions (see Decisions)

- [ ] At Almorica, the castle reads as a solid castle at 135°, 180°, 225° and 270°, shown before/after
- [ ] The castle back shows no gate, torch glow or banner copied from the front; it is the front's plain masonry down to the battlefield's height, and ground below that (as 16 does)
- [ ] Golyat's houses look like houses from behind: their backs mirror the front's windows
- [ ] New faces take their texture from the game's own data at runtime; the mod ships none
- [ ] With a Yaw Offset of zero, the Default View looks exactly as unmodded

## Where 16 left it

User, reviewing 16 (2026-11-28): "its much better. the gate wall itself is off … the earth sides look a lot better." Screenshot: `analysis/harness/t16-review2-gate.png`.

- Since 16, every new face keeps its far side only down to its solid's own wall, and is plain earth below that (docs/hidden-sides-build.md, step 8).
- A structure's back therefore mirrors its front, wrapped down to the battlefield's height: Almorica's castle back shows the gate, portcullis, torch glow and carvings of the front.
- A house's back mirrors its front, windows included.

## What the data offers (found in 16)

- **The atlas reuses generic tiles.** A UV patch is shared by many tiles when it is plain masonry, rock or earth. A gate, a torch, a banner or a carved slab is painted once.
  - On Almorica's 1,698 stock side triangles, 968 share their patch with 5 or more others; 254 are one-offs.
  - The one-offs cluster on the castle front's features. Terrain risers and map edges are almost all reused.
  - Picture: `analysis/harness/t16-tile-reuse.png` (red one-off, through yellow and green, to blue for 5 or more).
- **So "plain stretch" (ADR 0003's choice for structure backs) can come from the mesh alone:** a tile is plain if its patch is reused. No atlas decoding, no per-map table.

## Proposal

1. **Tile roles.** Tag each stock tile once per map with:
   - edge paint (16 has this);
   - owner, ground or structure (16 has this: a structure is under a roof or a non-ground material);
   - generic or feature (new: patch reuse).
2. **Structure backs** take only generic tiles of their own front, wrapped. The gate, torches and banner never cross to the back.
   - Down to which height? The open question below.
   - The torch glow is painted into the feature tiles, so it goes too. If any glow comes from the vertex-colour animation, the near light (16, step 9) already keeps it off the back.
3. **House backs** mirror the façade, windows included (decided). Unchanged from 16.
4. **The gate opening.** Almorica's gate cells (x = 0, z ≈ 4–12) have no top. Check whether the back face there should be closed wall, which follows from the rule above, or an opening.
5. **Prototype first**, with `tools/hstest/render` (it textures from the atlas offline) and the categories view, then in the game.

A prototype behind an experiment flag was started at the end of 16 and reverted when this became its own ticket. The reuse test is O(n²) as written; a hash of UV keys makes it linear.

## Decisions (user, 2026-11-28)

- **Castle back below the battlefield's height: ground**, as 16 does now (plain earth from the map's outer edge). Only the part above takes castle masonry.
- **House backs: mirrored**, windows included, as 16 does now. The generic-tile filter applies to the castle's features (gate, torches, banner), not to house façades.
- **Plain stretch for the castle:** implied by "the gate wall itself is off". The castle back takes the front's generic tiles, not its gate.

Open for the agent: how to tell a castle front from a house front, now that they're treated differently. Both are structures. A house is under a sloped roof or roof material; the castle's top is flat stone that the outer edges don't stand under. And check that the generic-tile rule doesn't strip a castle front down to too few tiles to wrap.

## More generally

The Hidden Sides now come from rules over the game's own tiles. Other routes were weighed in 16's review:
- **A per-map table** of source faces, the mod's own coordinates (ADR 0003 allows it). A fallback for showcase maps; not scalable to 394 maps.
- **Texture synthesis** (quilting generic tiles into seamless walls): smoother walls, much more code.
- **Shipping painted backs:** ruled out. The mod ships no game data or texture (ADR 0001, 0003).

The tile-roles model keeps to the first route and replaces several of 16's heuristics with one tag.
