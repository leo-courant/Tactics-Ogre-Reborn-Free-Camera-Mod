# The camera turns in Quarter Turns only

**Superseded** on 2026-12-07 by [ADR 0007](0007-free-turning-as-in-triangle-strategy.md): the camera turns freely again.

The player turns the camera only by Quarter Turns. The view rests on a Quarter Angle (0°, 90°, 180°, 270°) and is between two only during a Quarter Turn's 0.3 s animation, like the game's own view step. The Free Turn, which turned the camera continuously to any Yaw Offset, is gone.

Decided by the user on 2026-12-06; built in ticket 38.

## Why

- A unit's sprite is drawn for four facings: front, front mirrored, back, back mirrored. At a Quarter Angle the mod shows each unit the facing that matches the turned map ([ADR 0004](0004-unit-facing-by-rotating-the-sprite-direction-tables.md)), so the picture is right.
- Between Quarter Angles no drawn facing matches. A Free Turn could stop there and stay: it settled onto a Quarter Angle only when let go within 10° of one.

## Considered options

- **Keep the Free Turn and always settle when let go:** rejected by the user. It keeps a second way to turn that can only ever end where a Quarter Turn would.
- **Keep the Free Turn as it was:** rejected. It leaves the view resting at angles where every unit faces wrongly.

## Consequences

- **Controller:** in Camera Mode each push of the camera stick left or right is one Quarter Turn; the stick has to come back to the middle before the next. A push during a turn adds to it, so turns still chain.
- **Keyboard and mouse:** R / T stay. Moving the mouse with the Camera Mode key held no longer turns the camera; the wheel still zooms.
- **Settings:** `stick_turn_speed`, `mouse_turn_speed`, `settle_degrees` and `invert_mouse_turn` are gone. An older settings file that still has them loads without a complaint.
- **Code for in-between angles stays for now:** the sprites' blended placement (ticket 15), `keep_view.c`'s correction and `ground.c`'s pivot still run during the 0.3 s turn. Simplifying them is separate work.
- **Analysis tools can still set any angle** through the `TORFC-YAW-OFFST` marker.
