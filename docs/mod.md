# The mod DLL

The mod is `dinput8.dll`, a proxy for the DirectInput DLL the game imports. Source is in `mod/src/`. Why it works this way: [ADR 0001](adr/0001-stock-exe-runtime-mod.md).

## Build

One-time setup: Zig 0.17.1, unpacked into `~/.local/opt` (Zig is one static binary; nothing goes system-wide).

```sh
curl -fLO https://ziglang.org/download/0.17.1/zig-x86_64-linux-0.17.1.tar.xz
echo "3581863e3cbcfd0fce0efc682ce7e9e93da96668a977791d356a26d2a7e9b17a  zig-x86_64-linux-0.17.1.tar.xz" | sha256sum -c
tar -xJf zig-x86_64-linux-0.17.1.tar.xz -C ~/.local/opt && rm zig-x86_64-linux-0.17.1.tar.xz
```

Then, from the repo root, whenever the source changes:

```sh
mod/build.sh        # -> build/dinput8.dll
```

`ZIG=/path/to/zig mod/build.sh` uses another Zig.

## Install and remove (Proton)

- **Install:** copy `build/dinput8.dll` into the game folder, next to `Tactics Ogre Reborn.exe`.
- **Remove:** delete `dinput8.dll` (and `tor-free-camera.log`) from the game folder. The game is then stock: Proton's log shows Wine's built-in `dinput8.dll` loading, and no mod log is written.
- **The launch option `WINEDLLOVERRIDES="dinput8=n,b" %command%` isn't needed under Proton Experimental.** Wine loads a DLL found next to the exe before its own built-in one. Tested 2026-11-27: the mod loaded with no override set, and the prefix has no dinput8 override either. So removing the override does not uninstall the mod; deleting the file does. The option is harmless, and may matter on other Wine or Proton versions; ticket 11 decides what the install instructions say.
- **With the test harness:** copy the file in, then run `tor.sh start` as usual. `TOR_ENV="WINEDLLOVERRIDES=dinput8=n,b"` works too and changes nothing.

## Log

Each start overwrites `tor-free-camera.log` in the game folder. A healthy start looks like this:

```
tor-free-camera 0.0.1 (ticket 03 tracer bullet) loaded as dinput8.dll into ...\Tactics Ogre Reborn.exe
exe base ..., .text RVA 0x1000 size 0x6591ee
in DllMain: pad poll pattern: 0 matches                       <- code still encrypted
waiting for decryption: redirected the exe's _initterm_e import (slot RVA 0x65bbc0)
game code running: first _initterm_e call from .text, return RVA 0x550b7b (analysis copy: 0x550b7b), ...
after decryption: pad poll found at 000000014010A420 (RVA 0x10a420, analysis copy: 0x10a420), 1 match; pad table at RVA 0xfc5910 ...
hidden sides: group draw at RVA 0x37d6aa (analysis copy: 0x37d6aa) hooked; ... switch at ...
proxy: real dinput8.dll loaded ...
```

Each map the game draws adds a line once, e.g. `hidden sides: mesh ... (9810 vertices): 5094 new vertices, 849 pieces ...`. The "switch" address is for `tools/memscan/hs.py`, which turns Hidden Sides off and on in the running game for before/after captures. It's an analysis aid, not a player setting.

## How the mod finds the game's code

- **Waiting for decryption.** `DllMain` runs while the game's code is still encrypted. It only redirects one slot of the exe's import table: `_initterm_e`, which the C runtime's startup always calls once, early. The first call to it from `.text` means decryption is complete, and none of the game's own initializers has run yet. That is where the mod does its setup, and where later tickets install their hooks. The full explanation is at the top of `mod/src/dllmain.c`.
- **Why not an earlier import.** `GetSystemTimeAsFileTime`, from `__security_init_cookie`, comes earlier in the analysis copy. But it never fires at run time, because the loader has already set the cookie through the load config.
- **Byte patterns, never addresses.** Hook points are found with `scan()` (`mod/src/scan.h`). Each pattern must match exactly once in the decrypted `.text`. Wildcard (`??`) every RIP-relative displacement, since those change when the game is rebuilt. To check a pattern against the analysis copy, scan `analysis/TOR.unwrapped.exe`'s `.text` section: one match is expected there, and none in the still-encrypted `analysis/TOR.exe`.
- **The RVAs in the log** are relative to the exe's load address, so they can be compared directly with the analysis copy, wherever Wine placed the exe.

| Hook point | Pattern in | RVA in the analysis copy | What it is |
|---|---|---|---|
| Pad poll | `PAD_POLL_PATTERN` in `dllmain.c` | `0x10a420` | Reads pads 0–3 with `XInputGetState` into a table at RVA `0xfc5910` (stride `0x14`) |
| Map group draw | `GROUP_DRAW_PATTERN` in `hidden_sides_hook.c` | `0x37d6aa` (the patched call at `+0x2c`) | Records the vertex pointer and draw for each group of the map mesh. The mod draws the Hidden Sides after it ([hidden-sides-build.md](hidden-sides-build.md)). |
