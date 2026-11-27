# 13: Hidden Sides for terrain

**What to build:** Every map's terrain is solid and textured from every Yaw Offset. Step risers, cliffs and the map's outer edges that the Default View never shows get faces and textures that match their surroundings, so nothing shows through to the backdrop. The approach comes from 12.

**Blocked by:** 12

**Status:** needs-triage (shape it once 12 has answered)

- [ ] On Golyat and Almorica, at every 45° of Yaw Offset, no terrain face is missing or untextured. Shown as before/after stills and a full-turn clip, like ticket 05's.
- [ ] Map outer edges have side walls all the way round
- [ ] New faces take their texture from the game's own data at runtime; the mod ships none
- [ ] With a Yaw Offset of zero, the Default View looks exactly as unmodded
- [ ] Checked on at least one more map than 05 covered
