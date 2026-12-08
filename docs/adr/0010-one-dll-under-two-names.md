# One DLL that loads as dinput8.dll or as xinput9_1_0.dll

The mod ships as `dinput8.dll`. The same file also works when renamed `xinput9_1_0.dll`, the game's other early-loaded input DLL, so a player can run it beside another mod that needs `dinput8.dll`. Decided by the user on 2026-12-08 (release grilling, Q15).

## Why

TO:R Editor (ztousignant88/tor-reborn-editor, December 2026), the most active modding tool for this game, installs its own `dinput8.dll` for its runtime options and refuses to overwrite one it didn't install. The game's exe imports `XINPUT9_1_0.dll` statically too, so a DLL under that name loads just as early, before the game's code is decrypted, which is what the mod's start needs ([ADR 0001](0001-stock-exe-runtime-mod.md)). It has four exports to pass on, against dinput8's one. `dinput8.dll` stays the default because Proton 10 and newer load it from the game folder with no launch option (Valve's Wine marks dinput8 "prefer native" for mod loaders). Under the second name, Proton needs `WINEDLLOVERRIDES="xinput9_1_0=n,b" %command%`. Only players with a clash pay that.

## Considered options

- **dinput8.dll only, documented as not usable with TO:R Editor's runtime options:** the simplest, but it shuts out the players most likely to want both.
- **Ultimate ASI Loader support (.asi):** no mod for this game uses it, and TO:R Editor doesn't, so it wouldn't remove the clash.
- **winmm.dll, dxgi.dll or d3d11.dll as the second name:** winmm has about 180 exports to pass on. dxgi and d3d11 are where ReShade, Special K and DXVK already sit.
