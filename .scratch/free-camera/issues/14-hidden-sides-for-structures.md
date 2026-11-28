# 14: Hidden Sides for structures

**What to build:** Buildings, walls and other structures look solid from every Yaw Offset. The Almorica castle back reads as the back of a castle wall, not a copy of its front: no second gate, no torches, no banner. House backs look like house backs. The approach comes from 12 and 16 (below). Props (crates, barrels) are ticket 18.

**Blocked by:** 16 (the generator's tile roles: edge paint, earth, structures)

**Status:** done (2026-11-28): accepted as the base for the editor (ticket 19)

- [x] At Almorica, the castle reads as a solid castle at 135°, 180°, 225° and 270°, shown before/after
- [x] The castle back shows no gate, torch glow or banner copied from the front; it is the front's plain masonry down to the battlefield's height, and ground below that (as 16 does). The braziers' halo sprites still show through the wall: ticket 21.
- [x] Golyat's houses look like houses from behind: their backs mirror the front's windows (unchanged from 16)
- [x] New faces take their texture from the game's own data at runtime; the mod ships none
- [x] With a Yaw Offset of zero, the Default View looks exactly as unmodded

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

## Result (2026-11-28)

How it works: [hidden-sides-build.md](../../../docs/hidden-sides-build.md), step 8, "Structures" and "Plain masonry".

- **Tile roles.** Each stock side tile is tagged once per map with how many triangles share its texture patch (a hash of its three UVs; linear). A tile is **generic** if both its triangles' patches are used 3 or more times.
- **House or castle.** A structure is a house if its top slopes, or uses a material that slopes elsewhere on the map; otherwise a castle. House backs mirror their front, as decided. Golyat's houses are unchanged (one low cobblestone step there now takes plain stone).
- **Castle backs.** A castle-back piece whose front tile isn't generic takes the nearest generic tile of the same front (same plane, within 6 cells), painted for both its edges, preferring the most reused. Plain stretches wrap down the wall from generic tiles only. Below the battlefield's height it is earth, as in 16.
- **Answers to the open questions:**
  - *Castle or house front:* by the top's material, as above. It is a guess: water or a floor whose material the outer edges never stand under counts as a castle too. That is why the rule stays this narrow (see below).
  - *Too few tiles to wrap:* not on Almorica (223 one-off tiles replaced, all from its own front). Where a front has no generic tile near (the `bg021` parapets, painted tile by tile), the back keeps 16's mirror.
  - *The gate opening* (x = 0, z 4–12, no top): the back face there is the wall at x = 1, closed, from the castle top down; plain masonry, then earth.
- **The torch glow** has two sources, neither in the tiles:
  - the front's vertex colours: 16's near light already keeps them off the back (the `farlight` capture shows them);
  - the braziers' halo sprites, drawn through solid walls: they slide across the back as the camera turns, and even show on the tower's side at 160°. New ticket 21.
- **Narrowed during the work.** A first version also re-sourced misfits under any "castle" top and searched other planes. On the interior map `bg111_07` that put teal ornament tiles on the walls. Now only the one-off tiles of a castle front change, from that same front; everything else is byte for byte as 16 drew it.
- **Checks:**
  - `hstest ... t16` and `t13` reproduce the previous build byte for byte on all 398 files.
  - All 398 files clean under ASan/UBSan. Offline: 1,540 of 3,510 one-off castle tiles replaced, on 144 maps; Almorica builds in 9.6 ms (16: 8.5 ms).
  - In the game (15:47–15:55, test save 001 checked on screen): Almorica 849 pieces, 8.2 ms. Yaw 0 differs from Hidden Sides off only in sprites, the scrolling help text and the cursor. Saves unchanged; game folder stock again (the mod's auto-written `tor-free-camera.ini` removed too).
  - Golyat was not loaded in the game: the test save is at Almorica. Its output differs from 16 in one step riser only (offline).
- **Captures** (`analysis/harness/`, gitignored): `t14a-{135,180,225,270}-{t16,on}.png`, `t14a-180-farlight.png`, `t14a-{160,200}-on.png` (halo parallax), `t14a-0-{off,t16,on}.png`, clips `t14a-spin-{t16,on}.mp4`, mod log `t14-mod.log`.
- **Tools:** `hs.py t16` and `hstest ... t16` bring back 16's castle backs; `render ... cat` colours replaced castle tiles green.

### Follow-ups (user's go-ahead, 2026-11-28)

The user asked whether a 3D editor would beat guessing. Agreed plan: keep the rules as the default, keep this ticket narrow, and add:
- ticket 19, a structure-back override tool (per-map table of source faces, coordinates only, as ADR 0003 allows);
- ticket 20, a contact sheet of every map at four angles, to find the maps the rules get wrong;
- ticket 21, the brazier halos drawn through walls.

### Still open

- Under Golyat's houses a few window tiles remain in the cliff (from 16; not touched here).
- The castle/house guess by material (above). Ticket 19 is the way out where it fails.

### Review (user, 2026-11-28)

Preview: https://claude.ai/artifact/3QVbsYJjUxoySZXnckVo14

"we are likely going to go back and forth like this a lot and waste tokens because you will definitely not get 100% of the maps 100% correct. i think i have to use an editor to do all the maps myself … happy to use what we have made as a base, and then i just iron out the details, like a paintbrush where i paint or apply the textures onto faces."

So the rules stop here: they are the first pass, and the user finishes each map in an editor (ticket 19).

