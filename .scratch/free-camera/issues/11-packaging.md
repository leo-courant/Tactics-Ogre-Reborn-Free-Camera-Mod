# 11: Packaging

**What to build:** A release zip that a player can install by hand, with install instructions for Proton and Steam Deck (the `WINEDLLOVERRIDES` launch option) and for Windows. It contains only the mod's own files, never game code or data, and is checked on a clean game install.

**Blocked by:** 09, 10

**Status:** done (2026-11-28), accepted by the user (2026-11-28)

- [x] The zip contains the mod DLL, the default settings file, a readme and a licence, and nothing from the game
- [x] Install and uninstall instructions are written for Proton/Steam Deck and Windows
- [x] On a clean install (game files verified through Steam), following the instructions gives a working mod
- [x] Uninstalling by the instructions returns the game to stock
- [x] The readme lists the controls and the settings
- [x] No absolute paths to the developer's machine remain in anything shipped

## Result (2026-11-28)

`tools/package.sh` builds `build/tor-free-camera-<version>.zip` (version in `mod/VERSION`, now 0.1.0). Licence: MIT (`LICENSE`), chosen by me at the user's request.

- **Contents:** `dinput8.dll`, `tor-free-camera.ini`, `README.txt`, `LICENSE.txt`, at the zip's root, with Windows line endings, 140 KB. The ini is `mod/tor-free-camera.ini`, the same file the DLL embeds (`#embed` in `settings.c`), so the shipped copy and the one the mod writes can't drift. Nothing from the game.
- **Readme** (`mod/dist/README.txt`): install and uninstall for Proton/Steam Deck and Windows (Windows marked untested, agreed with the user), the controls for both devices, the settings, known limits (structure backs from 14/16, DirectInput pads from 17, game updates), and the game build it was made for (15883459).
- **No build-machine paths:** the script fails if any shipped file names `/home/`, `/var/home`, `/tmp/`, `\Users\` or the build user's name; the DLL has none.
- **Clean install:** Steam verified the game files (no errors), then `dinput8.dll` from the zip was copied in, exactly as the readme says, with no launch option. Every part of the mod started; the `tor-free-camera.ini` it wrote is byte-identical to the shipped one; in the Battle, R and an L2 flick each did a Quarter Turn.
- **Uninstall:** deleting the three files left the folder as Steam installed it, and a second Steam verification passed with no errors.
- **Saves: not clean this time.** Button presses that got out of step ran through the stronghold's Data › Save and created `GAME-00000002.SAV` and a new `SYSTEM-00000000.SAV` (14:31). With the user's OK the system file was restored from `analysis/save-backup-t05/` (hash matches again); both stray files are kept in `analysis/save-stray-t11/`. Deleting `GAME-00000002.SAV` was left to the user (a safety check stops the agent deleting it). `docs/testing.md` now warns about blind presses at the stronghold.

## Comments

- 2026-11-27 (ticket 03): under Proton Experimental the `WINEDLLOVERRIDES` launch option isn't needed. Wine loads `dinput8.dll` from the game folder first anyway, and uninstalling means deleting the file. The instructions can keep the option as harmless insurance for other Wine/Proton versions, but must not present removing it as the uninstall. See `docs/mod.md`.

## Note (2026-11-28)

Ticket 19's painted edits will ship with the mod (slice 5): the zip's contents and `tools/package.sh` checks change then. The edits are coordinates only, so "nothing from the game" still holds.

Done in ticket 19 slice 5 (2026-11-28):
- The zip gains the folder `tor-free-camera-edits/` with `mod/edits/*.txt` (Windows line endings).
- `package.sh` runs `tools/editor/meshes.py check` first, and its path check now looks inside the folder too.
- The readme's install and uninstall steps name the folder.
- Packaging now needs the game installed: the check reads the map files.
