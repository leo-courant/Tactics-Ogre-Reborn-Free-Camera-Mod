# 16: Hidden Side textures match their surroundings

**What to build:** A new face from ticket 13 should look like the ground it stands on. Today it borrows the far side of its block. When that far side is painted differently, the copy shows it where it doesn't belong.

Reported by the user on 2026-11-27 (ticket 13 review): on Golyat, a new stone riser has a strip of water painted along its foot, with no water nearby. Likely cause: the block's far side stands in a water channel, and the artists painted water into that riser's bottom tile. The same new face is also much darker than the stock face beside it, because the far side sits in shadow (its baked vertex colours).

**Blocked by:** 13

**Status:** done (2026-11-28); review round 2 accepted for the earth sides, the gate wall moved to 14, the map objects to 18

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

### Review round 1 (user, 2026-11-28)

"It's almost good." Two spots were still wrong:
- Golyat's cliffs carried house windows: "here I would just have dirt for everything. for most things you would put dirt."
- Almorica's castle back was a patchwork of castle and sand: "we can mirror the other face. or just have plain stone." The rest was good.

What changed (docs/hidden-sides-build.md, step 8, "Earth below the solid's own wall"):
- Each column of a new face keeps its far side only as far down as the solid's own wall. Below that it is earth: plain tiles of the map's outer edge.
- House faces (under a roof, or under a material the outer edges never stand under) are used only for house backs.
- Replacements match only the top edge's paint, because foot-paint matches pulled in house ground floors.
- Result, offline: Golyat's cliffs are dirt or stone, and Almorica's castle back is castle wall over plain stone.
- All 394 maps clean under ASan; slowest build 46 ms.

- In the game (14:42–14:52, the user's go-ahead, test save 001 checked on screen):
  - Golyat: 384 pieces, 130 re-sourced, 3.6 ms; the reported cliff is plain dirt at 90°.
  - Almorica: 849 pieces, 154 re-sourced, 6.9 ms; the castle back is castle over plain stone, with two or three stray castle tiles left in the stone.
  - Saves unchanged; game folder stock again.
  - Captures: `t16a4-*`, `t16g4-*`; clips `t16a-spin-{t13,on}.mp4`, `t16g-spin-t13b.mp4`, `t16g-spin-on2.mp4`.
- Review page updated (version 2): https://claude.ai/artifact/NpKTRXKojtaJfBZoTRf7sm

### Review round 2 (user, 2026-11-28)

"its much better … the earth sides look a lot better." Two things were left, and both became their own tickets at the user's request:
- **The gate wall is off.** The castle back mirrors its front's gate, torches and carvings. Ticket 14 now carries a proposal: structure backs take only generic tiles (texture patches the atlas reuses) of their own front. Screenshot: `analysis/harness/t16-review2-gate.png`.
- **Crates don't turn.** Map objects are single pre-drawn isometric pictures, the same at every angle. New ticket 18. Screenshot: `analysis/harness/t16-review2-crates.png`.

### Open

- **For 14:**
  - Under Golyat's houses a few window tiles remain in the cliff (structure backs copy the front).
  - Wrapping a castle front's plain tiles can repeat its gate lower down.
- **Two materials in one atlas column**, or maps drawn in several groups with different atlases, would let a wrong edge through. Not seen on the test maps.

## Comments

- 2026-11-28, 14:33: launched for review-round captures just before the ticket 08 session's "please wait" arrived. Its run had created GAME-00000002.SAV, which the load list preselects, so this session loaded 002 instead of 001. Nothing was saved: all hashes were unchanged afterwards (002 identical to before launch; SYSTEM back to d5a4bb66…, restored by that session). The game folder is stock. Waiting for the saves to be settled before testing again.
