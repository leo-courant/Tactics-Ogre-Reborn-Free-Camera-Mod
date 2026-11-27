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
