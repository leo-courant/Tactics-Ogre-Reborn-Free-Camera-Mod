# 16: Hidden Side textures match their surroundings

**What to build:** A new face from ticket 13 should look like the ground it stands on. Today it borrows the far side of its block. When that far side is painted differently, the copy shows it where it doesn't belong.

Reported by the user on 2026-11-27 (ticket 13 review): on Golyat, a new stone riser has a strip of water painted along its foot, with no water nearby. Likely cause: the block's far side stands in a water channel, and the artists painted water into that riser's bottom tile. The same new face is also much darker than the stock face beside it, because the far side sits in shadow (its baked vertex colours).

**Blocked by:** 13

**Status:** needs-triage

- [ ] Find the cases: a census with `tools/hstest` of pieces whose source face stands on a different footing than the new face. That means a different foot height, or water. Find out how to tell water from the mesh: a separate group, the rewritten vertex alpha (2 to 30 in memory, purpose unknown, [battle-maps.md](../../../docs/battle-maps.md)), or the atlas.
- [ ] Pick a better source for those pieces. Candidates: the same cell's own visible side, or the nearest visible riser with the same footing, falling back to the far side.
- [ ] Brightness: decide whether new faces keep the far side's lighting or take the near side's.
- [ ] Before/after on Golyat and Almorica at 90°, 180° and 270°. Yaw 0 unchanged.
