# 84: Camera Mode stays off when a part the turned view needs is off

**What to build:** [ADR 0009](../../../docs/adr/0009-turning-is-all-or-nothing.md). Sort the mod's parts into those a turned view needs and the extras. If any needed part didn't start, Camera Mode, Quarter Turns and Free Turns stay off for the whole session, the view is never turned, and the game plays as stock. The extras keep being turned off one at a time, as now.

Decided by the user, 2026-12-08 (release grilling, Q5).

**Blocked by:** none

**Status:** in progress (2026-12-08): an agent, for the 0.9.0 beta (ticket 94)

## Notes

- The proposed split, to check against the code: needed are yaw (View build, frame camera), Camera Mode (camera input, pad read, keyboard and mouse), Hidden Sides (group draw), facing (sprite bank), placement (sprite offset) and cursor (cursor move, facing choice). Extras are the fade, glow, map objects, keep view and ground. If something listed as an extra turns out to break a turned view when missing, move it to the needed list and say why in the ticket.
- Find what each part does today when its pattern isn't found (`docs/mod.md`, "How the mod finds the game's code"). The log must say plainly why Camera Mode is off, e.g. `camera mode: off for this session: hidden sides could not start`.
- Reset Camera and the settings file still load; nothing crashes.
- Ticket 83's Version Notice shows the count of parts off.

## Acceptance

- [ ] For each needed part, a test build with its pattern broken: the game starts, Camera Mode never turns the view, and the log says why.
- [ ] For each extra, a test build with its pattern broken: turning still works, without that extra.
- [ ] `docs/mod.md` lists the two groups.
