# The camera turns freely again, as in Triangle Strategy

The camera turns to any angle and rests there, as it did before ticket 38. This supersedes [ADR 0005](0005-quarter-turns-only.md) (Quarter Turns only). The camera as a whole copies Triangle Strategy's battle camera, using the closest equivalent Tactics Ogre allows:

- **Free turning.** Holding the camera stick turns smoothly, and the view stays where the player lets go, with no settle. A quick flick of the stick still makes a Quarter Turn, and a setting turns the flick off. Triangle Strategy added the same flick after its demo.
- **A slight tilt** between 30° (the Default View's) and 45°, held by the player at any angle (ticket 65).
- **A see-through window** that follows the cursor (ticket 67): built as whole walls and houses fading ([ADR 0008](0008-walls-and-houses-fade-by-pieces.md)).

Decided by the user on 2026-12-07, in ticket 57's interview: "you could summarize this entire ticket as just do exactly what triangle strategy does".

## Why

- **Sprites at an in-between angle look acceptable.** ADR 0005 dropped the Free Turn because a unit has only four drawn facings. The user looked at the in-game captures from the Free Turn era (https://claude.ai/artifact/8FJ4HYAJQycjNakaM6ZGeo, from ticket 15). Each unit stands upright on its cell and shows its nearest facing, as the game's own Bird's-eye View shows its frames 45° off. Triangle Strategy does the same with eight facings, and one review notes that its facings are sometimes hard to read.
- **Little code.** Ticket 38 removed only the input side of the Free Turn. Everything downstream still runs at any angle during each 0.3 s Quarter Turn (`analysis/camera-grill/facts.md`, section 3).
- **Hidden Sides hold up at the diagonals.** The holes found at 45° and 315° come from the game's own mesh, and they stay as the game made them (ticket 36's rule).

## Considered options

- **Quarter Turns only (ADR 0005):** replaced by the user.
- **3D stand-ins under the sprites** so units face correctly at any angle: rejected. It would cost far more than anything else in the mod. The user's rule for this design: closest equivalent, no over-engineering, no new art.

## Consequences

- **Controls.**
  - **Controller, Camera Mode:** the right stick left/right turns freely, and a quick flick is a Quarter Turn. The right stick up/down tilts, and zoom moves to the D-pad up/down.
  - **Keyboard and mouse:** Tab held with the mouse turns (left/right) and tilts (up/down). R and T are Quarter Turns, and the wheel zooms.
  - **Reset Camera:** L3 or F puts the turn back to 0° and the tilt back to 30°.
- **Facings.** Units and map objects show their nearest facing, switching 5° past halfway ([ADR 0004](0004-unit-facing-by-rotating-the-sprite-direction-tables.md)). Camera-relative Input picks the grid direction nearest the screen's, with the same 5° margin. A Bird's-eye View turns by the Quarter Angle nearest the turn, as before.
- **Checks.** Checks and pictures now cover the diagonals (45°, 135°, 225°, 315°) as well as 90°, 180° and 270°. 0° still needs no check.
- **The window** ([ticket 67](../../.scratch/free-camera/issues/67-see-through-window-follows-the-cursor.md)) works on whatever the map draws, at every angle. It never hooks Direct3D 11 (ADR 0003). The game's own render state blends the map, so it is drawn half-transparent, not as a screen-door: whole Pieces fade ([ADR 0008](0008-walls-and-houses-fade-by-pieces.md)).
