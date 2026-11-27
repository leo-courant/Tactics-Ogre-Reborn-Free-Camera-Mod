# 11: Packaging

**What to build:** A release zip that a player can install by hand, with install instructions for Proton and Steam Deck (the `WINEDLLOVERRIDES` launch option) and for Windows. It contains only the mod's own files, never game code or data, and is checked on a clean game install.

**Blocked by:** 09, 10

**Status:** ready-for-agent

- [ ] The zip contains the mod DLL, the default settings file, a readme and a licence, and nothing from the game
- [ ] Install and uninstall instructions are written for Proton/Steam Deck and Windows
- [ ] On a clean install (game files verified through Steam), following the instructions gives a working mod
- [ ] Uninstalling by the instructions returns the game to stock
- [ ] The readme lists the controls and the settings
- [ ] No absolute paths to the developer's machine remain in anything shipped
