# 16: Hidden Side textures match their surroundings

**What to build:** A new face from ticket 13 should look like the ground it stands on. Today it borrows the far side of its block. When that far side is painted differently, the copy shows it where it doesn't belong.

Reported by the user on 2026-11-27 (ticket 13 review): on Golyat, a new stone riser has a strip of water painted along its foot, with no water nearby. Likely cause: the block's far side stands in a water channel, and the artists painted water into that riser's bottom tile. The same new face is also much darker than the stock face beside it, because the far side sits in shadow (its baked vertex colours).

**Blocked by:** 13

**Status:** done (2026-11-28), pending the user's review of the lighting choice

- [x] Find the cases: a census with `tools/hstest` of pieces whose source face stands on a different footing than the new face. That means a different foot height, or water. Find out how to tell water from the mesh: a separate group, the rewritten vertex alpha (2 to 30 in memory, purpose unknown, [battle-maps.md](../../../docs/battle-maps.md)), or the atlas.
- [x] Pick a better source for those pieces. Candidates: the same cell's own visible side, or the nearest visible riser with the same footing, falling back to the far side.
- [x] Brightness: decide whether new faces keep the far side's lighting or take the near side's. Neither alone worked in the game: near side's light, levelled to the far side's per wall and height (see Result).
- [x] Before/after on Golyat and Almorica at 90°, 180° and 270°. Yaw 0 unchanged.

## Result (2026-11-28)

Worked on branch `t16-hidden-side-textures` (a separate worktree, while ticket 08 ran in the main checkout; the game was handed over between the two sessions). How it works: [hidden-sides-build.md](../../../docs/hidden-sides-build.md) steps 8 and 9.

- **Cause, wider than reported.** Riser tiles are painted for where they sit: a top tile shows the edge of the top above it (grass overhang, the side of a pool), a bottom tile what it stands on (a water line). Copying the far side carried those edges onto faces that don't have them.
  - The reported riser (Golyat, 90°) had a water strip at its foot.
  - Worse were water bands halfway up the map edges and the castle back: the side of the water at the far edge, copied at the same height.
- **Census** (`tools/hstest`, new `misfit`/`resourced` stats): Golyat 239 of 387 pieces, Almorica 293 of 849, all 394 maps 104,812 of 372,637 (104,747 found a better tile).
- **Telling water from the mesh:** by the atlas column of the top. Each map keeps one top material per column, 1/16 of the atlas wide (Golyat: dirt, grass, cobblestone, water). The vertex alpha wasn't needed. The cell records also hold a terrain type (`+0x48`; Golyat's water is `06`), but the mod reads only the mesh.
- **Better source:** the nearest whole tile painted for the piece's own edges. It prefers the far side's own face, then the map's outer edge, then any wall, and wraps a face's plain tiles down tall walls. Two rules were tried and dropped along the way: preferring the same atlas column, and preferring the wall above. Both turned cliffs into castle or house fronts.
- **Brightness, decided from in-game captures:**
  - *Far side's light* keeps its shadows as blotches: Golyat's dark patches.
  - *Near side's light* (the tops above and in front) is clean on Golyat but far too bright on Almorica's castle back, whose top is sunlit.
  - *Chosen:* near light, levelled per wall and height step to the far side's mean. No blotches, and the far side's level and darkening towards the foot are kept.
  - `hs.py farlight` and `hs.py t13` bring back the old light or the old textures in a running game.
- **Hairlines:** re-sourced tiles first showed thin light lines between rows in the game (filtering at the tile's edge). Their UVs are now inset by about a texel.
- **Checks:**
  - All 394 maps clean under ASan; slowest build 36 ms offline. In the game: Golyat 3.2 ms, Almorica 6.2 ms.
  - Yaw 0 diff (t13 vs on, Almorica): only sprites and the cursor.
  - Saves unchanged; game folder stock again.
  - `t13` mode reproduces ticket 13's output byte for byte.
- **Captures** (`analysis/harness/`, gitignored):
  - `t16a3-*` (Almorica) and `t16g3-*` (Golyat): each of 90, 180 and 270 in modes t13, farlight and on.
  - Clips `t16g-spin-t13.mp4` and `t16g-spin-on.mp4`.
  - Earlier lighting attempts: `t16a-*`, `t16g-*`, `t16a2-*`, `t16g2-*`.
  - The mod log: `t16-mod.log`.
- **New offline tools:** `tools/hstest/atlas.py` decodes a map's BC7 atlas; `render` can texture with it and zoom. The renderer's light is a guess.

### Open

- **For 14:**
  - Under Golyat's houses a few window tiles remain in the cliff (structure backs copy the front).
  - Wrapping a castle front's plain tiles can repeat its gate lower down.
- **Two materials in one atlas column**, or maps drawn in several groups with different atlases, would let a wrong edge through. Not seen on the test maps.
