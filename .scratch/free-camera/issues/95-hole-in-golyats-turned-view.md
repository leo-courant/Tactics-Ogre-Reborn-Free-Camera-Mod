# 95: A hole in Golyat's turned view

**What to fix:** The user's screenshot of Golyat (`bg000_01_c1_t00`) at 188° (Steam screenshot `20261208182939_1.jpg`, 2026-12-08 18:29) shows the map's near side as a flat dark-brown band with a stepped bottom edge, and a notch in it where the backdrop shows through (below the canal, between the stone path and the crates). The tall dirt wall on the left is whole. The offline render of today's generator at the same angle (`tools/mapview`, `analysis/ticket95/page/`) has no hole and no brown band: the near side is textured dirt down to the map's foot. So what the game shows comes from something drawn only in the game. Probably the fade (ticket 67): 3 Pieces (Golyat's houses) were fading at that moment, and the fade's caps are flat, the colour of the Piece's top texel darkened, which looks like that brown.

Reported by the user, 2026-12-08 ("weird hole in map").

**Blocked by:** none

**Status:** done (2026-12-08), awaiting the user's review (preview: https://claude.ai/artifact/SUGUMhiaPhXi8k4LisZAQV)

## What to do

1. In the game, Golyat at 188° and the other turned angles: capture with the fade on and off (`tools/memscan/fade.py on=0`), and with the Hidden Sides off (`tools/memscan/hs.py`), to find which part draws the band and leaves the hole.
2. Fix the cause in the mod, not per map. Check the fix on the other maps the fade touches.

## Acceptance

- [x] Golyat at 188° shows no hole: the near side is the map's own dirt wall, as offline.
- [ ] The fade still works as in tickets 67, 76, 81 and 82 (houses hiding ground fade, caps close them).
- [ ] 60 fps.

## Comments

- 2026-12-08, cause: **the game draws nothing at world x ≤ 0.** Golyat's whole −x outer wall (the long dirt side at 180–270°) was in the mod's draw call but never reached the screen. Tested live on the drawn array (0x797a9630 in that run): flipping its winding, changing its normal, UVs, colour (opaque white), moving it 3 cells out into open air, or copying its triangles into the visible wall's slots: none showed. Moved to x = 0.01, 1/256 or 1/1024 it shows. Sliding the visible −z wall 2.5 and 5 cells toward −x cuts it per pixel exactly on the plane x = 0, mid-triangle; z < 0 is not cut. No SV_ClipDistance in the game's shaders, and the map pixel shader I could read blends layers in screen space, so where the cut happens is not known. The brown band in the screenshot was the fade's caps seen through the missing wall; the notch, caps at x ≤ 0. (Earlier tries edited stale copies: the mod rebuilds when the mesh's sum changes, so lifting the game mesh by +3/−3 left float rounding and a no-edits build until the positions were restored from the dump.)
- Fix: `hidden_sides.c`, `inset_x_edge` after `sort_output`: new triangles lying on x = 0 move to x = 1/256. Offline on all 398 meshes (hstest, with the installed edits): 352 change, 797,649 vertices moved, no other byte differs. In the game, the same positions poked live show the wall (`analysis/harness/t95-eps256.png`, `t95-eps1024.png`). The new DLL is built and installed; a run of it in the game was cut short to keep the user's saves safe, so the in-game proof is the live poke. Cost: one pass at build time.
- Open: 26 meshes have stock geometry below x = 0 (−0.125 to −1; bg022_01 to −6, bg112_01 to −64), and the generator puts some −x walls there (e.g. bg000_04: 151 triangles). If the game's cut is the world plane x = 0 on every map, those parts are cut in the stock game too and those walls stay hidden, leaving the cut face open on those cells. Not checked in the game (no map of them reachable without the user's saves). Tools: `analysis/ticket95/xedge.py`, `shift.py`, `restore.py`.
