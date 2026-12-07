# Unit facing turns with the camera by rotating the sprites' direction tables

A unit's sprite shows its facing as drawn for the Default View, whatever the camera does. The game never looks at the camera for it ([camera-code.md](../camera-code.md#unit-facing)). So when the Yaw Offset turns the view, the mod makes each sprite show the frame for its direction as seen from the turned camera. It does this by permuting the direction table in each loaded sprite data file ("SAS3"), not by patching code. With q = the Yaw Offset rounded to whole quarter turns, the entry a sprite looks up for direction k becomes the original entry for (k + q) mod 4. At q = 0 the original table is written back exactly.

Accepted 2026-11-27 in ticket 06, where it was found and tried: at 90°, 180° and 270° every unit in the test Battle shows the frame that matches how the map turned, and back at 0° the stock frames return.

This departs from [ADR 0002](0002-yaw-through-the-game-camera.md)'s rule of never writing the game's state. That rule is about the camera, where the game's own code fights a value it didn't set. The direction tables are asset data loaded once. The game never recomputes them, so it can't undo the change or be misled by it.

## Considered options

- **Wrapping the sprite code** (SetAnimation `0x2e2820`, the animation tick `0x2e42e0`, the keyframe apply `0x2e3b80` and the draw `0x2e1760`): turn the sprite's direction byte on entry and back on exit. Rejected for now. It needs four hooks with a depth guard, and about twenty places read the byte, several of them inline, so some would still be missed. It stays the fallback if writing the data ever causes trouble.
- **Writing each unit's direction:** rejected. The direction is game state, used for back attacks and Wait facing.
- **Leaving facing alone:** rejected. At 180° every unit looks the wrong way round, which undoes the point of turning the camera.

## Consequences

- **Quarter turns only.** A sprite has four facings. Between Quarter Angles the nearest one is shown. The switch happens 5° past the halfway point, so a Yaw Offset of exactly 45° doesn't flicker. The camera turned in Quarter Turns only for a while because of this ([ADR 0005](0005-quarter-turns-only.md)); since [ADR 0007](0007-free-turning-as-in-triangle-strategy.md) it rests at any angle again, and units there show their nearest facing, as the game's own Bird's-eye View does.
- **Up to a quarter of a second of lag.** A sprite picks up the new table entry at its next keyframe. That's at most 16 ticks when idle. Animations with longer keyframes switch later.
- **Every sprite bank is turned**, not only units, so spell and effect animations that use directions turn too. Not checked yet for spells and effects. Map objects are covered below.
- **A few places still use the unturned direction.** Three draw paths mirror an extra offset (sprite `+0x54`) for odd directions (`0x2e2a51`, `0x2e236e`, `0x2e33e0`). The front/back anchor check `0x2e2770` does too. The offset is 0 when idle; attack and knockback animations haven't been checked. That belongs with sprite placement (ticket 15).
- **Tables reloaded by the game are noticed.** The mod keeps each slot's original and what it wrote. If the live table no longer matches what it wrote, the game has loaded new data, and the mod takes that as the new original.

## Map objects turn the same way (ticket 18, 2026-12-06)

Map objects (bushes, rocks, braziers, crates and the like) are sprites with the same four facings as units ([camera-code.md](../camera-code.md#map-objects)): one picture, and per animation a direction table that reads "the picture, mirrored, the picture, mirrored". So the permuted tables already say that at 90° and 270° a map object should show its picture mirrored. That is also the side the map's light comes from at those angles. But a single-frame map object never looks its table up again, so only the animated ones (the braziers) followed. The user chose (2026-12-06, from a preview of the options) to mirror every map object at 90° and 270°, like the units: whenever the mod rewrites a table, it sets each map object's animation again (`mod/src/map_objects.c`), and every map object then reads its turned entry.

Considered and rejected:

- **Never mirroring map objects** (leaving their bank slots out of the permutation): each would keep its stock picture, lit from the wrong side at 90° and 270°.
- **Real 3D boxes for box-like objects** (crates, barrels, stands), unwarped from the picture: at a Quarter Angle a picture of a box already lines up with the grid. Boxes would only improve the 0.3 s Quarter Turn and invent the backs of objects, at a large cost.

Consequences: during a Quarter Turn a map object is a flat cut-out facing the camera, and it switches to its mirrored picture with the units, 5° past halfway. A map object's animation restarts when it switches (only visible on animated ones, such as a brazier's flame).

## The cursor hand is left out (ticket 45, 2026-12-06)

The blue hand that points at the cursor's cell is a sprite with a table like a map object's, so permuting every slot drew it mirrored at 90° and 270°. It is a pointer, not a thing on the map, and has no facing to turn, so its slot keeps the game's table ([camera-code.md](../camera-code.md#the-cursor-hand-and-the-at-label)). "Every sprite bank is turned" above now has this one exception.
