# 10: Settings file and keyboard/mouse Camera Mode

**What to build:** A small `.ini` settings file next to the mod DLL holds rotation speed, invert options, the settle-onto-Quarter-Angle strength and every binding, for controller and keyboard.

On keyboard and mouse:
- Two keys do a Quarter Turn left and right whenever the game is Awaiting Input.
- Holding a key enters Camera Mode under the same rules as the controller: moving the mouse left and right does a Free Turn, and the wheel steps the zoom.
- A key does Reset Camera.

Default keys come from the free list in `docs/camera-survey.md`, for example R and T for the Quarter Turns.

**Blocked by:** 08

**Status:** ready-for-agent

- [ ] A missing settings file is created with commented defaults on first run
- [ ] A broken or partial settings file falls back to defaults for the bad entries and logs why
- [ ] Changing rotation speed, invert, settle strength and each binding in the file takes effect in game
- [ ] Holding the Camera Mode key while Awaiting Input lets the mouse do a Free Turn and the wheel zoom, with no input reaching the game
- [ ] The Quarter Turn keys turn one Quarter Turn per press while Awaiting Input, and do nothing otherwise
- [ ] The Reset Camera key works at any time
- [ ] No default key or button is one the game uses in a Battle
