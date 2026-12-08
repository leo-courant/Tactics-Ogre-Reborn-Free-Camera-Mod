# 86: The DLL also works renamed xinput9_1_0.dll

**What to build:** [ADR 0010](../../../docs/adr/0010-one-dll-under-two-names.md). The one `dinput8.dll` also works when a player renames it `xinput9_1_0.dll`, so it can sit beside TO:R Editor's runtime options (or any other mod that ships `dinput8.dll`). Under that name it passes the four XInput 9.1.0 exports on to the system's real `xinput9_1_0.dll`. The log's first line already names the file it was loaded as.

Decided by the user, 2026-12-08 (release grilling, Q15).

**Blocked by:** none

**Status:** ready-for-agent (2026-12-08)

## Notes

- The game's exe imports `XINPUT9_1_0.dll` statically (checked in `analysis/TOR.unwrapped.exe`'s import table, 2026-12-08), so the DLL loads before the game's code is decrypted, as under the dinput8 name.
- `mod/src/proxy.c` forwards to the system's `dinput8.dll` today. Make it pick what to forward by the name it was loaded as, and add the XInput exports to `dinput8.def`. Check that the mod's redirect of the exe's `XInputGetState` import (ticket 08) still reaches the real function, not the proxy's own export in a loop.
- Under Proton the second name needs `WINEDLLOVERRIDES="xinput9_1_0=n,b" %command%` (Valve's Wine prefers a game-folder copy for dinput8 only). Check both with and without it, so the README can say what happens without it.
- TO:R Editor (https://github.com/ztousignant88/tor-reborn-editor) is GPL-3.0. Only install its released build to test side by side; copy nothing from it.

## Acceptance

- [ ] Under the dinput8 name, nothing changes (log, controls).
- [ ] Renamed `xinput9_1_0.dll` with the launch option: every part starts, an Xbox-type pad and keyboard and mouse work, and the log says `loaded as xinput9_1_0.dll`.
- [ ] Beside TO:R Editor's runtime `dinput8.dll`: both mods' logs show them started.
- [ ] `docs/mod.md` and `mod/dist/README.txt` ("Using TO:R Editor too?") updated.
