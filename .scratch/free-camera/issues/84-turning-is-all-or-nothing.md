# 84: Camera Mode stays off when a part the turned view needs is off

**What to build:** [ADR 0009](../../../docs/adr/0009-turning-is-all-or-nothing.md). Sort the mod's parts into those a turned view needs and the extras. If any needed part didn't start, Camera Mode, Quarter Turns and Free Turns stay off for the whole session, the view is never turned, and the game plays as stock. The extras keep being turned off one at a time, as now.

Decided by the user, 2026-12-08 (release grilling, Q5).

**Blocked by:** none

**Status:** in progress (2026-12-09): code done and checked offline, merged with ticket 83 on branch ticket-83; game runs to do (the table below; the user was playing, runs wait until the game is free)

## Notes

- The proposed split, to check against the code: needed are yaw (View build, frame camera), Camera Mode (camera input, pad read, keyboard and mouse), Hidden Sides (group draw), facing (sprite bank), placement (sprite offset) and cursor (cursor move, facing choice). Extras are the fade, glow, map objects, keep view and ground. If something listed as an extra turns out to break a turned view when missing, move it to the needed list and say why in the ticket.
- Find what each part does today when its pattern isn't found (`docs/mod.md`, "How the mod finds the game's code"). The log must say plainly why Camera Mode is off, e.g. `camera mode: off for this session: hidden sides could not start`.
- Reset Camera and the settings file still load; nothing crashes.
- Ticket 83's Version Notice shows the count of parts off.

## Acceptance

- [ ] For each needed part, a test build with its pattern broken: the game starts, Camera Mode never turns the view, and the log says why.
- [ ] For each extra, a test build with its pattern broken: turning still works, without that extra.
- [ ] `docs/mod.md` lists the two groups.

## Done (2026-12-08, an agent)

**The split** is one table, `mod/src/parts.c` (`parts.h` names the parts); `docs/mod.md` ("How the mod finds the game's code") lists it with what a turned view looks like without each part. Ticket 83's count can read `parts_off()`.

- **Needed:** yaw (View build, frame camera), hidden sides (group draw), facing (sprite bank), placement (sprite offset), cursor (cursor move, facing choice), **keep view** (moved here, below), kbm (keyboard and mouse: `PeekMessageW`, `GetCursorPos`), camera mode (pad poll, camera input, pad read).
- **Extras:** fade (Figures only, below), cursor hand, map objects, ground (turn about the cursor), glow.
- **Moved to needed: keep view.** Without it the camera's own moves go the wrong way on a turned screen, and where the game corrects them the correction feeds itself: the left stick's pan ran to 1e14 at 180° (ticket 22), the cursor following ran off the map after a few presses (ticket 41), a view step put the target 23 cells off the map (ticket 43). All four of its hooks count (pan, cursor following, view step clamp, keep-on-screen). Keep-on-screen has never been seen running, but works as the cursor following does, so it counts too; if you'd rather not lose Camera Mode over it, it's one line to make it an extra.
- **Found on the way: the fade's log was wrong.** Its patterns only give the Figures: the walls and houses fade through Hidden Sides' group draw whatever they find. So a miss now logs `no Figures (walls and houses still fade)` instead of `nothing fades`.
- **Made stricter:** the frame camera's View build call at `+0x9b` was a fallback (`units drawn as stock when turned`); it is now part of yaw, so missing it turns Camera Mode off.
- **Not parts** (a fallback keeps a turned view whole): the vertex ring (draws not split: the largest, 10.9 MB, fits the 32 MB ring) and mode 4's scale (a turned pan stops at the map's box, as before ticket 68).
- **Shared pattern:** ground's battle getter is the fade's too, so the ground test build has both off.

**When a needed part is off** (`dllmain.c`): the needed parts start first, each saying in the log whether it did. Then the log says, e.g.

```
camera mode: off for this session: hidden sides could not start (a game update may have moved the code they look for); the view is never turned, the game plays as stock, and the extras are left out
parts: without hidden sides: open backs of walls and cliffs
parts: 1 off: hidden sides
```

The pad hook then passes every state through and never runs the keyboard's tick (the settings file is still read), so nothing can change the Yaw Offset, which stays 0, where every needed part that did start changes nothing (GLOSSARY: zero means unmodded). The extras aren't started at all, so no Figures either. With every needed part on, each extra starts on its own as before, and the last line is `parts: all 13 started` or `parts: N off: ...; Camera Mode on without them`.

**Test builds:** `tools/break-builds.sh` builds one DLL per part into `build/break/` (`TORFC_BREAK=text mod/build.sh`: a pattern or import name holding the text finds nothing; nothing in `mod/src` changes). It checks first that each text hits exactly the patterns its line names (a wrong text fails it: checked).

**Checked offline:** `make dll` and all 14 test builds compile with `-Werror`; every pattern still matches once in `analysis/TOR.unwrapped.exe` at the documented RVAs, and the frame camera's call at `+0x9b` is View build's, so the normal build starts every part as before.

**With ticket 83 (2026-12-09, branch ticket-83):** the Version Notice's "N parts off" is `parts_off()` from this table, the same count as `parts: N off: ...`; `dllmain.c` installs the notice last, whether or not Camera Mode is on. `make dll` and all 14 `build/break/` DLLs still build with `-Werror` (the pattern check also shows no break text hits the notice's three patterns).

## Game runs (to do)

| Part broken (`build/break/`) | Expected | Seen |
|---|---|---|
| (normal build) | `parts: all 13 started`; turning works | |
| yaw | `camera mode: off for this session: yaw could not start`; LT + stick, R / T, Tab + mouse don't turn | |
| hidden-sides | same, naming hidden sides | |
| facing | same, naming facing | |
| placement | same, naming placement | |
| cursor | same, naming cursor | |
| keep-view | same, naming keep view | |
| kbm | same, naming kbm; the controller doesn't turn either | |
| camera-mode | same, naming camera mode | |
| pad-poll | `camera mode: no pad poll`, then the same, naming camera mode | |
| fade | `parts: 1 off: fade; Camera Mode on without them`; turning works, walls fade, no Figures | |
| cursor-hand | turning works, the hand mirrored at 90° | |
| map-objects | turning works, no `map objects: N made to look...` line | |
| ground | `parts: 2 off: fade and ground`; turns about the middle of the screen | |
| glow | turning works; Almorica's brazier halos show through walls | |
