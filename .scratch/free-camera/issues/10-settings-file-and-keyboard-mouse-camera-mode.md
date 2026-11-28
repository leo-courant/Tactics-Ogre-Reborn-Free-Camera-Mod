# 10: Settings file and keyboard/mouse Camera Mode

**What to build:** A small `.ini` settings file next to the mod DLL holds rotation speed, invert options, the settle-onto-Quarter-Angle strength and every binding, for controller and keyboard.

On keyboard and mouse:
- Two keys do a Quarter Turn left and right whenever the game is Awaiting Input.
- Holding a key enters Camera Mode under the same rules as the controller: moving the mouse left and right does a Free Turn, and the wheel steps the zoom.
- A key does Reset Camera.

Default keys come from the free list in `docs/camera-survey.md`, for example R and T for the Quarter Turns.

**Blocked by:** 08

**Status:** done (2026-11-28), accepted by the user on review

- [x] A missing settings file is created with commented defaults on first run
- [x] A broken or partial settings file falls back to defaults for the bad entries and logs why
- [x] Changing rotation speed, invert, settle strength and each binding in the file takes effect in game
- [x] Holding the Camera Mode key while Awaiting Input lets the mouse do a Free Turn and the wheel zoom, with no input reaching the game
- [x] The Quarter Turn keys turn one Quarter Turn per press while Awaiting Input, and do nothing otherwise
- [x] The Reset Camera key works at any time
- [x] No default key or button is one the game uses in a Battle

## Result (2026-11-28)

Review page (private artifact): https://claude.ai/artifact/P6jaiPxwB1ungMGKSFdf6w. How it works: the comments at the top of `mod/src/settings.c`, `mod/src/kbm.c` and `mod/src/camera_mode.c`; the file's entries are in `docs/mod.md` ("Settings file"). Captures in `analysis/harness/` (gitignored): `t10-game-jl.mp4` (the game's own J/L step), `t10-keys.mp4`, `t10-mouse.mp4` (its zoom half is from the first build, with the bits swapped), `t10-wheel.mp4`, `t10-wheel-cmp.png`, `t10-leak-pair.png`, `t10-padtable-kb.txt`, the files tried (`t10-broken.ini`, `t10-speed.ini`, `t10-default.ini`), the mod's logs `t10-mod-run1.log`, `t10-mod-run2.log`.

- **The game's side:** keyboard and mouse come from window messages, taken by one `PeekMessageW(PM_REMOVE)` loop; the pointer from `GetCursorPos`. DirectInput serves only generic game controllers (now ticket 17). The mod redirects both imports; a message it takes becomes `WM_NULL`, so no `WM_CHAR` follows. In Camera Mode `GetCursorPos` returns where the pointer was, and the real pointer is put back each frame.
- **The wheel's zoom:** the mod sets a zoom bit in the input word the camera input reads (`0xce1a20`), for one call. `0x2000000` zooms in and `0x4000000` out (the first build had them swapped).
- **Defaults:** Tab (Camera Mode), R/T (Quarter Turns), F (Reset Camera); controller LT/L3 and the right stick as in 08. The controller's L2 and L3 are the one exception to "no key the game uses", by the hybrid decision on 08.
- **Settings file:** written with comments when missing. A file with six bad lines logged each with its line number and kept the rest (Y rebound, mouse invert on). Changes applied in the running game within a second (rebinding, invert, `mouse_turn_speed` 0.25 → 0.5: 120 px turned 60°).
- **Keyboard and mouse in the game:** R, T, T, F went 90°, 0°, 270°, 0°. With Tab held, 240 px turned 60° and stayed at 300°; a turn let go at 275° settled on 270°. Wheel up, down, down, up went Near, Default, Far, Default. Left and right clicks in Camera Mode did nothing and the ring kept its selection; the pad's A, Start and left stick never reached the game. During the AI turn, T and Tab did nothing and F reset.
- **Removed:** ticket 06's `[ ] \` debug keys.
- **Saves:** byte-identical; game folder stock again (`tor-free-camera.ini` removed too).
- **Not tested:** the controller settings (`camera_mode` on another button, `camera_stick = left`, stick inverts) in the game; they go through the same code as 08's defaults. Mouse4/Mouse5 bindings.

## Comments

- 2026-11-28 (user, on the review page): accepted as shown, including the default keys (Tab, R, T, F).
