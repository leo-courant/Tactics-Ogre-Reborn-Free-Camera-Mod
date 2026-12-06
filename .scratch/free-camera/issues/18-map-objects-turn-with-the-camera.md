# 18: Map objects turn with the camera

**What to build:** Crates, barrels, signs and other map objects look right at every Yaw Offset. Today they are flat pictures drawn for the Default View: they show the same face whatever the angle, so a crate looks pasted on once the map turns. Bushes and rocks suffer less, being roughly round.

Reported by the user on 2026-11-28 while reviewing ticket 16: "some assets are just static no matter the angle, such as the crates. it's less dramatic for the bushes but the crates look off." Screenshot: `analysis/harness/t16-review2-crates.png` (Golyat, turned).

**Blocked by:** none (can be studied with `tools/memscan/turn.py` and the offline tools) Previews first, the user decides.

**Status:** in progress (2026-12-06)

## What is known

- **They are not in the map mesh.** The offline renderer, which draws only the mesh, shows no crates or bushes.
- **Each object is one pre-drawn isometric picture.** Every map pack holds a 128×128 BC7 texture per numbered map object (`Mapobj05`, `Mapobj09`, …, docs/battle-maps.md).
  - Golyat: a bush, the crate, a barrel and a sign.
  - Almorica: a bush, a rock and a brazier stand, plus two 1024×256 strips of 8 torch-flame frames.
  - Picture: `analysis/harness/t16-map-objects.png`.
  - One picture per object, so there is no other side to show.
- **How they are drawn is half known.**
  - The map render function draws "the map objects first (records at its `+0xbd70`, 0x120 bytes each)" (docs/battle-maps.md).
  - Ticket 15 found "sprite props such as bushes and rocks" in the units' depth-sorted draw list (docs/camera-code.md). Which path the crates take, and whether as camera-facing quads, is to be confirmed.
  - Their geometry may be in `bg_common.dat` (not decoded).

## Options

1. **Mirror at odd Quarter Angles.** At 90° and 270° the two visible sides of a box swap left and right, so flipping the picture horizontally keeps a box's drawn edges on the turned grid. Cheap. Turns between Quarter Angles still show a cardboard cutout.
2. **Real boxes for box-like objects** (crate, barrel, sign base, brazier stand).
   - The picture shows the top and two sides as parallelograms. Unwarp each into a face texture and build a textured box at the object's cell, of the height the picture shows.
   - Hidden faces copy their opposite face, as 13 does.
   - Alpha keeps the crate's open slats.
   - Needs: where each object stands and how big it is, a way to draw the box (the game's map pipeline or the mod's own draw), and a rule for which objects are boxes.
3. **Leave organic objects as cutouts** (bushes, rocks, trees), possibly with option 1. Billboards are the usual look for foliage.

Likely shape: research first (draw path, positions, sizes), then option 1 for everything, then option 2 for the box-like objects.

## Acceptance (draft)

- [ ] On Golyat, the crates and barrels read as solid objects at 90°, 180°, 270° and while turning freely, shown before/after
- [ ] Bushes and rocks don't look worse than today at any angle
- [ ] Nothing changes at Yaw Offset 0
- [ ] No game data shipped

## Note (2026-11-28)

The user will finish Hidden Side textures by hand in an editor (ticket 19). This ticket is about map objects (sprites, not the map mesh), so it doesn't clash. If option 2 (real boxes) is chosen, the boxes' positions and textures could be set by hand in the editor instead of found by rules.

## Comments

- 2026-12-06, the user, triage, after the dispatcher explained ticket 34 and recommended ready-for-agent for 34 and 18: "ok do that for those then". Ready for an agent, previews first: nothing goes into the mod before the user has judged the previews.
