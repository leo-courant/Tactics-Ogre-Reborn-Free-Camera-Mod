# 92: The release play test on Bazzite and the Steam Deck

**What to do (the user):** With the release candidate zip, the README in hand, and the game files verified in Steam first:
1. **Bazzite (this PC), Proton's default stable version (not Experimental), DualSense:**
   - Install from the zip exactly as the README says; the Version Notice shows.
   - Play a Battle: Free Turn, flick, Tilt, zoom, Reset Camera, the cursor at a turned angle, with the DualSense and Steam Input on (Steam's default).
   - **Ticket 17:** set Steam Input off for the game, restart, try Camera Mode again. Write down whether it works.
   - **The defaults' feel (Q2):** try `stick_tilt_speed` 30 against 20 live in the ini; keep 30 unless 20 feels better.
   - Update: install the zip again over it after editing the ini; the edit survives.
   - Uninstall by the README; verify the game files in Steam: no errors.
2. **Steam Deck, Game Mode:** copy the mod in from Desktop Mode, then play a Battle in Game Mode with the Deck's own controls: the Version Notice, Camera Mode with L2, the speeds on the Deck's sticks.

Windows is not tested: the README and the page say so (release grilling, 2026-12-08, Q10).

**Blocked by:** 83, 84, 85, 86, 87, 88

**Status:** ready-for-human (2026-12-08): once 83 to 88 are done, the user plays it, on Bazzite with the DualSense and on their Deck

## Acceptance

- [ ] Both machines pass, or each problem found is a new ticket.
- [ ] Ticket 17's answer is written into ticket 17 (Steam Input off works: wontfix; fails: the known limit stays, as the README says).
- [ ] Any default the user changed is in `mod/tor-free-camera.ini` and `docs/mod.md`.
