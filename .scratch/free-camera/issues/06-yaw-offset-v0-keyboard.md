# 06: Yaw Offset v0, keyboard

**What to build:** The first real slice of the mod. In a Battle, a debug key adds 15° of Yaw Offset through the game's own camera and another key does Reset Camera. The map turns around the point at the centre of the screen, unit sprites show the correct facing, and the cursor still selects the squares it appears to be over.

**Blocked by:** 04

**Status:** ready-for-agent

- [ ] Pressing the debug key repeatedly turns the view in 15° steps, all the way around
- [ ] The map rotates around the centre of the screen; what was centred stays centred
- [ ] Unit sprites face correctly at several Yaw Offsets, shown in screenshots
- [ ] Moving the cursor and choosing a square still picks the square shown under the cursor
- [ ] Reset Camera returns the Yaw Offset to zero and leaves Bird's-eye View as the game has it
- [ ] With the mod's Yaw Offset at zero, the game looks and behaves exactly as unmodded

## Comments

- 2026-11-27 (from 05): past about 135°, maps go see-through where their Hidden Sides lack faces (`docs/hidden-sides.md`). That's expected until 13 and 14 land, so judge this ticket on the camera, not on the missing faces. Unit facing frames weren't checked in 05; check them here.
