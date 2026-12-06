# 41: Cursor following on a turned view runs off the map at 180°

**What to build:** When the cursor walks off the screen on a turned view, the camera follows it on the turned screen, at every Quarter Angle, and never leaves the map.

Found in ticket 37 (2026-12-06), while testing its option 1.

**Blocked by:** none

**Status:** in progress (2026-12-06)

## What happens

- At 180°, at rest on Denam at Almorica (save 001, Denam's first turn), D-pad right walks the cursor toward the castle, behind its wall. For 8 presses the camera doesn't move; then each press moves it about twice as far as the last, along the game camera's stock right axis (1, 0, -1): target x 21.0, 23.5, 28.8, 40.1, 63.1, 109.3 after presses 11 to 16. The screen then shows only the backdrop.
- Older than ticket 37: the build before it (1aef101) does exactly the same, to the third decimal, and so do both ticket 37 builds (the pivot isn't involved: it stays on the target throughout). Clips: `analysis/harness/t37r-p-180-rest.mp4` (1aef101), `t37o-p-180-rest-clip.mp4` (ticket 37 option 1).
- The same at 180° after a pan (`t37o-p-180-pan-*`). At 90° and 270° the same walk toward the castle is followed correctly (`t37o-p-090-*`, `t37o-p-270-*`).
- It looks like ticket 22's flaw: a move measured on the turned screen (through View build) and made along the game camera's stock right and up, which at 180° point the other way on screen, so each correction pushes further out. Ticket 22 corrected the left stick's pan and the keep-point call (`0x3a3640`), but that call never ran in ticket 37's traces, so the cursor following goes through some other code. Candidates from ticket 37: the keep-cursor-on-screen search `0x398e60` and what places the camera after it.
- A related artefact: with the camera written by `analysis/camfix.py` onto Denam while the cursor was far away, the first press ran off at 180° in every direction (`t37o-m-*`, ticket 37's test notes).

## Acceptance (draft)

- [ ] At 90°, 180° and 270°, walking the cursor toward the castle from Denam (16 presses) keeps the camera on the map and the cursor on screen
- [ ] The same after a 0.3 s pan
- [ ] Nothing changes at Yaw Offset 0

## Comments

- 2026-12-06, the user, triage: "41 ready for agent".
