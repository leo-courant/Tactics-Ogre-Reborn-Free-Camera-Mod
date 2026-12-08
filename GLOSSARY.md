# Tactics Ogre Reborn Free Camera

A mod for Tactics Ogre: Reborn (Steam, PC) that lets the player rotate the battle camera, which the game otherwise keeps at one fixed angle.

## Language

### Camera

**Default View**:
The game's own angled view of a battle map, with the grid running diagonally on screen and height shown: the middle Preset View.
_Avoid_: Original angle, iso view, vanilla camera

**Preset View**:
One of the game's three fixed camera views on a battle map, which the game's "Camera: Rotate Left/Right" controls step between: the Default View in the middle and a Bird's-eye View on each side. Zoom is separate: each Preset View can be seen at any of the game's three zoom steps.
_Avoid_: Camera angle, camera preset

**Bird's-eye View**:
One of the two Preset Views looking straight down on the battle map, each turned 45° from the Default View so the grid lines up with the screen; height cannot be seen. With Auto-Center Selection on, the game also switches to the right one by itself while the player picks a destination or target. With a Yaw Offset, a Bird's-eye View turns by the Quarter Angle nearest the Yaw Offset, so the map keeps the player's orientation and the grid still lines up with the screen (decided 2026-11-27).
_Avoid_: Top-down mode, overhead view, 2D map

**Snap-back**:
The game showing the Default View by itself while a Battle plays something out (an action, a skill, story dialogue), then putting the player's Preset View back when a player unit's turn starts.
_Avoid_: Camera reset, recenter

**Yaw**:
The camera's rotation around the vertical axis of the battle map.
_Avoid_: Rotation, spin, heading. "Rotate" in the game's own control names means stepping between Preset Views, which changes Yaw and tilt together in 45° steps, not free Yaw.

**Yaw Offset**:
How far the player has turned the camera away from the Default View's yaw. The mod's only addition to the camera; zero means unmodded.
_Avoid_: Camera angle, rotation amount

**Quarter Angle**:
A Yaw Offset that is a whole number of quarter turns (0°, 90°, 180°, 270°), so the grid runs diagonally on screen just as in the Default View. A Quarter Turn ends on one; a Free Turn can rest anywhere (decided 2026-12-07, [ADR 0007](docs/adr/0007-free-turning-as-in-triangle-strategy.md), which replaced ADR 0005's Quarter Angles only).
_Avoid_: Corner, preset angle, snap point

**Quarter Turn**:
The player action that turns the camera, eased, to the next Quarter Angle one way: from a Quarter Angle a full quarter, from between two the rest of the way to the next. A quick flick of the camera stick, or R / T. Quarter Turns made during one add up, so two flicks end 180° round.
_Avoid_: Rotate, snap, 90° step

**Free Turn**:
The player action that turns the camera continuously for as long as the camera stick is held (or the mouse moves with the Camera Mode key held), and leaves it exactly where it is let go, at any Yaw Offset: nothing settles onto a Quarter Angle. Back since 2026-12-07 ([ADR 0007](docs/adr/0007-free-turning-as-in-triangle-strategy.md)), as in Triangle Strategy.
_Avoid_: Free rotation, free camera, settle (the old pull onto a Quarter Angle, gone)

**Tilt**:
How far the Default View looks down, which the player can raise from the game's own 30° up to 45° at any Yaw Offset, to see past a wall or a terrace, and which stays where it is left (ticket 65, [ADR 0007](docs/adr/0007-free-turning-as-in-triangle-strategy.md)). In Camera Mode: the camera stick up/down, or the mouse up/down with the Camera Mode key held. A Preset View step keeps it: a Bird's-eye View looks as the game draws it, and stepping back to the Default View returns to the held Tilt. 30° means unmodded.
_Avoid_: Pitch, angle, elevation, camera height

**Reset Camera**:
The player action that returns the Yaw Offset to zero and the Tilt to 30°, leaving everything else about the camera (including Bird's-eye View) as the game has it.
_Avoid_: Recenter, default camera

### Maps

**Hidden Side**:
A face of a battle map's terrain or structures that the Default View never shows, such as the back of a castle wall, the far side of a step, or a map's outer edge. The game often leaves these faces out or untextured. The mod gives them faces and textures so that every Yaw Offset looks solid. A Hidden Side is the far face of a solid (a cell of the map, or a thick wall), which keeps the solid's thickness. It is never the reverse of an existing face: that looks like the inside of an empty box.
_Avoid_: Back face, backside, blind side

**Map Object**:
A thing standing on a battle map that isn't part of its terrain or structures: a bush, rock, crate, barrel, sign or brazier. Each is one picture drawn for the Default View, always facing the camera, like a unit. At 90° and 270° every Map Object shows its picture mirrored, as units show their other side (decided 2026-12-06, ticket 18).
_Avoid_: Prop, sprite prop, asset, map prop

**Piece**:
A part of a battle map that stands clear above its surroundings, such as a wall, a tower or a house, worked out from the map's shape alone: the cells 2 or more steps above the ground around them, side-touching cells making one Piece. In a turned view, a Piece that hides walkable ground (any cell with a top) fades to half-transparent, wherever the cursor and the units are, from the height of the lowest ground beside it up, closed by dark caps where it is cut, and comes back once it hides no ground and the view has turned 10 degrees past where it last hid (decided 2026-12-08, tickets 67, 76 and 81, [ADR 0008](docs/adr/0008-walls-and-houses-fade-by-pieces.md)). Plain terrain (hills, cliffs, steps) is never a Piece and never fades. Walkable raised ground is not a Piece either (ticket 82): if units can step onto two thirds of its cells from the ground beside it without ever stepping up (at most 2 cells in), it is ground and stays solid, like plain terrain; this also keeps a short stretch of wall solid when its top is a walkway level with the rest of its wall.
_Avoid_: Wall (a Piece is also a house or a tower), building, occluder, see-through window; "piece" in the Hidden Sides build log means something else (a run of new faces)

**Figure**:
A unit drawn a second time, faint (35%) and over everything in front of it, because something the fade leaves in place (terrain, or the part of a Piece below its fade) still hides it. At every angle, the Default View included (decided 2026-12-08, ticket 67).
_Avoid_: Silhouette, ghost, outline

### Input

**Camera Mode**:
The state the player holds a button to stay in, during which their inputs steer the camera instead of the game. Only available while the game is Awaiting Input; letting go, or the game no longer Awaiting Input, returns to Gameplay Mode and keeps the Yaw Offset.
_Avoid_: Free camera, rotation mode

**Gameplay Mode**:
The normal state, in which the player's inputs go to the game as in the unmodded game.
_Avoid_: Normal mode, game mode

**Camera-relative Input**:
Cursor movement that follows the screen's directions (up means up the screen) regardless of Yaw Offset.
_Avoid_: Screen-space controls

### Scope

**Battle**:
A fight on a battle map. The only part of the game where the mod changes the camera; the world map and menus are untouched.
_Avoid_: Fight, combat, stage

**Awaiting Input**:
The moments in a Battle when the game is waiting on the player: moving the cursor, choosing a destination or target, browsing menus. Not the enemy turn, actions playing out, or dialogue.
_Avoid_: Player turn, player phase (the player's turn also contains moments that are not Awaiting Input)

### Release

**Version Notice**:
The small line the mod draws in a screen corner from the game's first frame until the title screen is left, naming the mod and its version (`Free Camera 1.0.0`), so a player sees at once that the mod is loaded. When a game update has left part of the mod unable to start, it says so and stays up until the first Battle (decided 2026-12-08).
_Avoid_: Splash, banner, watermark, overlay

**Tested Game Build**:
The Steam build number of the game a release was checked on, named in its readme and on its mod page.
_Avoid_: Game version, supported version
