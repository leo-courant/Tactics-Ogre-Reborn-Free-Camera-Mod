# 10: Settings file and keyboard/mouse Camera Mode

**What to build:** A small `.ini` settings file next to the mod DLL holds rotation speed, invert options and every binding, for controller and keyboard. On keyboard and mouse, holding a key enters Camera Mode under the same rules as the controller: moving the mouse left and right turns the camera, the wheel zooms, and a key does Reset Camera. Default keys are ones 02 found the game leaves free in a Battle.

**Blocked by:** 08

**Status:** ready-for-agent

- [ ] A missing settings file is created with commented defaults on first run
- [ ] A broken or partial settings file falls back to defaults for the bad entries and logs why
- [ ] Changing rotation speed, invert and each binding in the file takes effect in game
- [ ] Holding the Camera Mode key while Awaiting Input lets the mouse turn the camera and the wheel zoom, with no input reaching the game
- [ ] The Reset Camera key works at any time
- [ ] No default key or button is one the game uses in a Battle
