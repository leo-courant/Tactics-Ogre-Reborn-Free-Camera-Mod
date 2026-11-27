# 13: Hidden Sides for terrain

**What to build:** Every map's terrain is solid and textured from every Yaw Offset. Step risers, cliffs and the map's outer edges that the Default View never shows get faces and textures that match their surroundings, so nothing shows through to the backdrop. The approach comes from 12: ADR 0003 and `docs/battle-maps.md`.

**Blocked by:** 12

**Status:** needs-info (built 2026-11-27; waiting on how to check a third map in the game)

- [x] On Golyat and Almorica, at every 45° of Yaw Offset, no terrain face is missing or untextured. Shown as before/after stills and a full-turn clip, like ticket 05's.
- [x] Map outer edges have side walls all the way round
- [x] New faces take their texture from the game's own data at runtime; the mod ships none
- [x] With a Yaw Offset of zero, the Default View looks exactly as unmodded
- [~] Checked on at least one more map than 05 covered: all 394 map files build offline, and a Golyat story-scene map built in the game. A third Battle map in the game needs Almorica won first.
- [x] Decide with the user what happens when a now-solid wall hides the battlefield from behind (Almorica at 180°): accept, fade or cut away. **Accept** (user, 2026-11-27): walls block the view as solid walls do; the player turns or uses a Bird's-eye View. Revisit once 14 gives the castle a plain back.

## Result (2026-11-27)

How it works: `docs/hidden-sides-build.md`. Review page (private artifact): https://claude.ai/artifact/1vHdDxSdxY4kKeuJCkSGvz, built from captures in `analysis/harness/` (`t13b-*` Almorica, `t13g-*` Golyat, `t13-spin-*` and `t13g-spin-*` clips; gitignored).

- **Generator** (`mod/src/hidden_sides.c`): finds every drop in the top surface on its −x/−z side and closes it with a face pointing −x/−z. The face is cut per cell-step, and textured and coloured from the face that closes the same solid on the far side. Almorica: 849 pieces, exactly the 849 missing riser cell-steps ticket 12 counted. Golyat: 384.
- **Hook** (`mod/src/hidden_sides_hook.c`): the map's group draw call goes through a stub. After each group's draw, the mod records one more vertex pointer and draw for that group's new faces. Build once per map (2–4 ms in the game), colours copied every frame.
- **Yaw 0 unchanged:** off/on pixel diffs show only sprites, cursor, flames and water. A control pair (off/off) shows the same water.
- **Fixed during the ticket:** the first build showed each riser half rock, half olive. The atlas paints each triangle separately, so a quad has no single UV map. Pieces are now cut along their source's own triangles.
- **Offline check:** `tools/hstest/run.sh` runs the generator under AddressSanitizer. All 394 map files are clean, slowest 61 ms.
- **Saves:** all three save files byte-identical after testing; game folder stock again.

### Open

- **Walls in front of the battlefield:** decided, accept (above).
- **Texture mismatches** (user, review): a new face can carry its far side's water strip or shadow. Ticket 16.
- **Sprites and props displaced at turned angles** (user, review): not caused by 13 (present with Hidden Sides off). Ticket 15.
- **Third map in the game.** Needs Almorica won. Options: play or script through the Almorica battle on the test save, or accept the offline check.
- **For 14:** Golyat's house backs are still long roof slopes (that's the mesh), and the castle back mirrors the front's gate and banner. Floating maps like `bg022_01` get ragged skirts. Off-axis walls get nothing.
