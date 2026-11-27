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
tor-free-camera 0.0.6 (ticket 08: Controller Camera Mode) loaded as dinput8.dll into ...\Tactics Ogre Reborn.exe
exe base ..., .text RVA 0x1000 size 0x6591ee
in DllMain: pad poll pattern: 0 matches                       <- code still encrypted
waiting for decryption: redirected the exe's _initterm_e import (slot RVA 0x65bbc0)
game code running: first _initterm_e call from .text, return RVA 0x550b7b (analysis copy: 0x550b7b), ...
after decryption: pad poll found at 000000014010A420 (RVA 0x10a420, analysis copy: 0x10a420), 1 match; pad table at RVA 0xfc5910 ...
hidden sides: group draw at RVA 0x37d6aa (analysis copy: 0x37d6aa) hooked; ... switch at ...
facing: sprite bank at RVA 0xd69dd0 (analysis copy: 0xd69dd0), 25 slots
placement: unit sprite offset at RVA 0x35fcc0 (analysis copy: 0x35fcc0); reference (1, 0, -1) at RVA 0x688db0 (0x688db0) now read from ...
yaw: View build at RVA 0x28b200 (analysis copy: 0x28b200) hooked; battle camera at RVA 0xce1c30 (0xce1c30); offset at ...; keys ] +15, [ -15, \ Reset Camera
cursor: cursor move at RVA 0x35f110 (analysis copy: 0x35f110) and facing choice at RVA 0x36bf50 (0x36bf50) hooked; directions at RVA 0xce1a2c (0xce1a2c), view controller RVA 0xd6abb0 (0xd6abb0)
camera mode: camera input at RVA 0x3a7cc0 (analysis copy: 0x3a7cc0) hooked; XInputGetState import at RVA 0x65b9a0 (0x65b9a0) redirected; hold L2 while Awaiting Input
proxy: real dinput8.dll loaded ...
```

Each map the game draws adds a line once, e.g. `hidden sides: mesh ... (9810 vertices): 5094 new vertices, 849 pieces ...`. Each camera object View build is given adds a line once (`yaw: View build used camera slot N`), each change of the camera the frame's view comes from adds `yaw: frame view from camera slot N`, a Battle's start adds `yaw: battle camera activated (Battle start): Reset Camera`, each time the Yaw Offset comes to rest at a new value adds `yaw offset: N degrees`, each Camera Mode event adds a `camera mode:` line (on, off and why, Quarter Turn, Free Turn let go, zoom, Reset Camera, L2 tap passed on), each new caller of the camera input adds `camera mode: camera input called from RVA ...: Awaiting Input`, and each change of the quarter turn units are shown at adds `facing: units shown turned by N quarter turns`. The "switch" address is for `tools/memscan/hs.py`, which turns Hidden Sides off and on in the running game for before/after captures. It's an analysis aid, not a player setting.

## Camera Mode on the controller (ticket 08)

Hold L2 while the game is Awaiting Input. Right stick left/right: a flick is a Quarter Turn, a hold is a Free Turn (settles onto a Quarter Angle within 10°). Right stick up/down: the game's zoom. L3: Reset Camera. Nothing else reaches the game. A quick L2 tap (under 0.25 s, nothing else touched) reaches the game as an L2 press when it's let go. How it works: the comment at the top of `mod/src/camera_mode.c`.

## Debug keys (ticket 06)

Until ticket 10 gives the keyboard its own Camera Mode, the Yaw Offset has keyboard keys, which the survey found free in a Battle ([camera-survey.md](camera-survey.md)):

| Key | Does |
|---|---|
| `]` | adds 15° of Yaw Offset |
| `[` | takes 15° away |
| `\` | Reset Camera (Yaw Offset 0) |

They work at any time the battle camera is in use. The offset turns the battle camera and the action camera; story scenes stay in the Default View, Bird's-eye View turns by the nearest Quarter Angle, and each Battle starts at 0 (ticket 07, comment at the top of `mod/src/yaw.c`). The keys are read with `GetAsyncKeyState`, so with the harness: `tor.sh key bracketright`, `bracketleft`, `backslash`. The offset is a float right after the marker `TORFC-YAW-OFFST` in the DLL's data (its address is in the log), so an analysis tool can also set any angle directly.

## How the mod finds the game's code

- **Waiting for decryption.** `DllMain` runs while the game's code is still encrypted. It only redirects one slot of the exe's import table: `_initterm_e`, which the C runtime's startup always calls once, early. The first call to it from `.text` means decryption is complete, and none of the game's own initializers has run yet. That is where the mod does its setup, and where later tickets install their hooks. The full explanation is at the top of `mod/src/dllmain.c`.
- **Why not an earlier import.** `GetSystemTimeAsFileTime`, from `__security_init_cookie`, comes earlier in the analysis copy. But it never fires at run time, because the loader has already set the cookie through the load config.
- **Byte patterns, never addresses.** Hook points are found with `scan()` (`mod/src/scan.h`). Each pattern must match exactly once in the decrypted `.text`. Wildcard (`??`) every RIP-relative displacement, since those change when the game is rebuilt. To check a pattern against the analysis copy, scan `analysis/TOR.unwrapped.exe`'s `.text` section: one match is expected there, and none in the still-encrypted `analysis/TOR.exe`.
- **The RVAs in the log** are relative to the exe's load address, so they can be compared directly with the analysis copy, wherever Wine placed the exe.

| Hook point | Pattern in | RVA in the analysis copy | What it is |
|---|---|---|---|
| Pad poll | `PAD_POLL_PATTERN` in `dllmain.c` | `0x10a420` | Reads pads 0–3 with `XInputGetState` into a table at RVA `0xfc5910` (stride `0x14`) |
| View build | `VIEW_BUILD_PATTERN` in `yaw.c` | `0x28b200` (entry; its first 15 bytes move to a gateway) | Turns a camera object into the view matrix. The mod hands it a turned copy of the battle camera ([ADR 0002](adr/0002-yaw-through-the-game-camera.md)). |
| Frame camera | `FRAME_CAMERA_PATTERN` in `yaw.c` | `0x28b700` (the `lea` at `+0x1d`, the View build call at `+0x9b`) | Picks the active camera from the array of five. Only read: its `lea` gives the battle camera's address, and the return address of its View build call tells the hook which call builds the frame's view. |
| Cursor move, facing choice | `CURSOR_MOVE_PATTERN`, `FACING_CHOICE_PATTERN` in `cursor.c` | `0x35f110`, `0x36bf50` (entries; 7 and 6 bytes move to gateways) | The only readers of the cursor direction bits. While each runs, the mod turns the pressed direction by the quarter turns the view is turned, then puts the game's bits back (ticket 09, [camera-code.md](camera-code.md#cursor-directions)). |
| Unit sprite offset | `SPRITE_OFFSET_PATTERN` in `placement.c` | `0x35fcc0` (the `movaps` at `+0x1f`, operand at `+0x22`) | Works out the world offset every unit and sprite prop is drawn with. The mod points its load of a reference direction at its own copy, turned by the Yaw Offset, so units and props stand on their cells (ticket 15, [camera-code.md](camera-code.md#unit-placement)). |
| Sprite bank | `BANK_USER_PATTERN`, `BANK_LOADER_PATTERN` in `facing.c` | `0x3423b0` (`lea` at `+0x10`), `0x2d9ca0` (slot count at `+0x16`) | Only read: where the sprite data lives, so unit facing can turn with the camera ([ADR 0004](adr/0004-unit-facing-by-rotating-the-sprite-direction-tables.md)). |
| Pad read | `XInputGetState` import, found through the pad poll's `call` at `+0x44` | slot `0x65b9a0` | The only way the game reads the pad. The mod redirects the slot and filters the state for Camera Mode (ticket 08). |
| Camera input | `CAMERA_INPUT_PATTERN` in `camera_mode.c` | `0x3a7cc0` (entry; 10 bytes move to a gateway) | The game's per-frame right-stick view step and zoom, run only while the player can move the camera. The mod counts its calls: that's Awaiting Input ([camera-code.md](camera-code.md#pad-input-and-awaiting-input)). |
| Map group draw | `GROUP_DRAW_PATTERN` in `hidden_sides_hook.c` | `0x37d6aa` (the patched call at `+0x2c`) | Records the vertex pointer and draw for each group of the map mesh. The mod draws the Hidden Sides after it ([hidden-sides-build.md](hidden-sides-build.md)). |
