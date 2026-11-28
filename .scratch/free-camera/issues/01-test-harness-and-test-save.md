# 01: Test harness and test save

**What to build:** An agent can reliably get the game into a Battle and observe it, with no help from the user: launch Tactics Ogre Reborn through Steam, take screenshots, send input through a virtual gamepad that the game accepts, and quit cleanly. A dedicated test save in the last slot, made from a new game, puts the game in an early Battle while it is Awaiting Input. The steps are written up as a short how-to that later tickets follow.

**Blocked by:** None (can start immediately)

**Status:** done (2026-11-27), accepted by the user (2026-11-28), save-slot change included

- [x] The game launches from the agent's shell and can be quit from it, without leaving stray processes
- [x] A screenshot of the running game can be taken and viewed by the agent
- [x] A virtual gamepad drives the game: the D-pad, face buttons, triggers, sticks and stick clicks all register in game (LT has no visible effect in a Battle; it is checked at the kernel level only)
- [x] Any `/dev/uinput` permission change was shown to the user before it was run (none was needed)
- [x] A test save exists in the last slot only, made from a new game, and loading it reaches a Battle that is Awaiting Input; no other slot was touched (the game has no fixed slots, so the test save is entry 001; see Result)
- [x] The how-to covers launch, screenshot, gamepad input, loading the test save and quitting, plus the gotchas found on the way

Testing rules: tell the user before each launch; Steam Cloud syncs saves, so never touch any slot but the last.

## Result

The harness is in `tools/harness/`, and the how-to is `docs/testing.md`.

- **No Steam window.** The game runs in a headless gamescope on the host, started as a transient systemd user unit through Proton Experimental with the Steam client running, so the user's screen is never taken over.
- **Pad.** A pure-Python virtual Xbox 360 pad on `/dev/uinput` (its own user unit) drives the game. The game shows Xbox prompts for it.
- **Screenshots** come from `gamescopectl`.
- **Checked twice from a cold start:** launch, load the test save, reach Denam's turn in the Gates of Almorica Battle (Awaiting Input), quit with nothing left running.

**Change from the ticket: no "last slot".** Saves form a list, not slots. The test save is entry 001 (`GAME-00000001.SAV`), the first one on this account. The user's own saves will be 002 and later, and `GAME-00000000.SAV` is the game's autosave. The test save sits on the Almorica Castle stronghold screen, just before its first battlefield. Battles themselves can't be saved.

**Seen on the way, for 02:**
- The game uses L3 in a Battle (it toggles fast-forward), so Reset Camera falls back to L2 + L3 per Q26.
- LT showed no effect.
- Right stick left/right switches to a flat, grid-aligned Bird's-eye View.
- The battle menu has a "Camera" entry.
- The full table is in `docs/testing.md`.
