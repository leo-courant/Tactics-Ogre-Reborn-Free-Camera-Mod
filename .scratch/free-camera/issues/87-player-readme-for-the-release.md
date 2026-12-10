# 87: The player's README for the first release

**What to build:** Bring `mod/dist/README.txt` in line with the release decisions (release grilling, 2026-12-08):
- **Proton (Q16):** "Proton 10 or newer (the default on Steam Deck and current Steam): nothing to do. On Proton 9 or older, or a build that ignores the DLL, add `WINEDLLOVERRIDES="dinput8=n,b" %command%`." The Version Notice is how to tell.
- **Install:** the zip's contents are extracted into the game folder. There is no ini to copy (ticket 85).
- **Update (Q8):** delete `dinput8.dll` and the `tor-free-camera-edits` folder, then install as new. Your `tor-free-camera.ini` stays, and new settings are added to its end.
- **Uninstall:** as today.
- **Is it loaded?:** the Version Notice (ticket 83) and what its parts-off line means (ticket 84).
- **Changing the speed (Q1):** the four speed entries by name, what each number means, and how to edit the file on a Steam Deck (Desktop Mode, Kate; the change applies within a second while the game runs).
- **Using TO:R Editor too? (Q15):** the rename to `xinput9_1_0.dll` and its launch option (ticket 86).
- **PlayStation pads (Q11):** turn Steam Input on, whatever ticket 92 finds.
- **Windows** stays marked untested (Q10). The Tested Game Build is 1.0.8.0, build 15883459.

Write for players, in plain words. The mod page (ticket 91) is built from the same facts.

**Blocked by:** 83, 84, 85 (for the 0.9.0 beta, ticket 94: the TO:R Editor section waits for 86 and is left out until then)

**Status:** done (2026-12-10), accepted by the user

## Acceptance

- [x] Every point above is in the README (the TO:R Editor section waits for 86), and nothing in it contradicts `docs/mod.md`.
- [x] Shown to the user before committing (the text itself is the preview).
