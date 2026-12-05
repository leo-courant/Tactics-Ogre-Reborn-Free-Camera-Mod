# The Yaw Offset turns the game's own camera, where the game builds its view

The mod applies the Yaw Offset inside the game's camera code, not at render level. It wraps the function that turns the camera object into the view matrix (View build, RVA `0x28b200` in the current build; see [camera-code.md](../camera-code.md)). It hands that function a copy of the camera in which the eye, the up vector and the forward vector are turned about the vertical axis through the look-at target, keeping the eye's distance. The game's own state is never written: the view index, the view table, the eye placement and the Snap-back layers stay as the game sets them.

Every consumer of the view goes through that function: the frame's view and projection matrices, mouse picking (through the inverse view), the sprites' billboard axes, and the keep-the-cursor-on-screen code. So they all see the same turned camera, and the turned view stays consistent with what the game does with it.

## Considered options

- **Render level** (rotating the view in the Direct3D 11 shader constants): rejected. The game would not know about the turn, so its mouse picking, sprite facing and cursor clamping would all be computed for the unturned view. Ticket 05 still uses it, but only as a throwaway look at the maps' hidden sides.
- **Turning the view table** (RVA `0xce2ea0`, one direction per Preset View): tried in ticket 04. The game does animate into a turned Default View by itself. But it places the eye on a plane 50 units from the world origin, so at 135–180° the eye sits twice as far away. The picture blurs (depth of field) and the cursor-visibility code loses the map. The table is also read directly in places the index doesn't reach, and the view-step transition writes the eye without it.
- **Writing the camera object's eye**: tried in ticket 04. It turns the view at once. But the game's chase modes then pull toward an eye it never chose, which can leave the camera stuck in a chase mode until the eye's destination is rewritten.

## Consequences

- Snap-backs, the view-step animation, the zoom and the restore of the player's Preset View need no extra work: the game still does them, and the turn is applied on top every frame. Ticket 07 then mostly means choosing when the Yaw Offset applies (Story scenes, Bird's-eye View), not undoing the game's own resets.
- The D-pad's mapping still follows the game's view index, not the turned view. Ticket 09 has to turn the cursor directions itself (the cursor code `0x35f110` branches on the view index).
- A turn of 0 must leave the copy bit-identical to the original, so an unmodded-looking game stays exactly unmodded.
- Some draw paths build their own look-at and don't go through View build. The view transition (`0x398450`) does it for internal maths only. The light/shadow view (`0x2db000`) must not turn. One more (`0x411520`) hasn't been looked at; ticket 06 checks it if something renders unturned.
- Ticket 06 confirmed the hook in the game (2026-11-27). The view turns about the centre of the screen in 15° steps all the way round, mouse picking hits the square under the pointer, and nothing rendered unturned, so `0x411520` didn't need looking at. A Yaw Offset of zero passes the game's own camera through untouched.
- Unit sprites pick their facing frame without the camera, so the hook alone leaves them facing as in the Default View. [ADR 0004](0004-unit-facing-by-rotating-the-sprite-direction-tables.md) turns them.
- Ticket 07 (2026-11-28): the game draws actions with its own camera (slot 3) and story scenes with another (slot 1), so the hook turns slots 0 and 3, leaves 1 and 2 alone, and eases the turn in and out over 0.3 s when the frame's camera changes. The game's own state still isn't written. A Battle's start and end are read from the battle camera's active flag.
- Ticket 22 (2026-11-29): some of the game's own camera moves measure a shift on screen through View build, so they see the turned view, but then move along the game camera's stock right and up. The left stick's pan and its clamp, and keeping a point on screen, are two such moves. At 180° their corrections fed themselves and the camera ran off the map. `keep_view.c` turns each such shift into the stock-axis move that gives it on the turned screen. It still turns about the game's target, which the game keeps on a plane in the air; ticket 37.
