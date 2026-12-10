# Testing in the game

How an agent runs Tactics Ogre Reborn, sees it and drives it, without help from the user. Built in ticket 01.

## Rules

- Tell the user before each test session. The game doesn't show on their desktop (it runs in a headless gamescope), and it is muted: `start` sends its audio to a silent null sink (`tor_mute`), which `stop` removes. Keep it that way (the user's wish, 2026-11-28); `TOR_SOUND=1` on start plays it, only if the user asks.
- Steam Cloud syncs saves. Never overwrite or delete a save that isn't the test save (see [The test save](#the-test-save)).

## Commands

The game runs on the host, but VS Code (and so the agent's shell) runs in a Flatpak sandbox. `tor.sh` therefore runs on the host through `flatpak-spawn --host`, while `pad` runs from the sandbox.

| Step | Command |
|---|---|
| Start the pad and the game | `flatpak-spawn --host tools/harness/tor.sh start` |
| Press buttons, then screenshot | `tools/harness/pad "tap a" "wait 1500" --shot NAME` |
| Is it running? | `flatpak-spawn --host tools/harness/tor.sh status` |
| Keyboard input | `flatpak-spawn --host tools/harness/tor.sh key Return Escape` |
| Mouse (any xdotool command) | `flatpak-spawn --host tools/harness/tor.sh xdo mousemove 960 540 click 2` |
| Record a clip | `flatpak-spawn --host tools/harness/tor.sh rec "$PWD/analysis/harness/NAME.mp4" 15` |
| Quit and clean up | `flatpak-spawn --host tools/harness/tor.sh stop` |

- `rec` records the screen for the given number of seconds (default 10) as a 960 px wide MP4. It returns when the clip is done, so run it in the background and drive the pad meanwhile. Give it an absolute path: it runs on the host.
- For a release clip (ticket 90), start the game with gamescope at 120 Hz, and record 1920x1080 at 60 fps, near lossless; then cut the clip and encode it again:

  ```sh
  flatpak-spawn --host env TOR_HZ=120 tools/harness/tor.sh start
  flatpak-spawn --host env TOR_REC_W=1920 TOR_REC_FPS=60 TOR_REC_CRF=10 TOR_REC_PRESET=ultrafast \
    tools/harness/tor.sh rec "$PWD/analysis/harness/NAME.mp4" 15
  ```

  - `TOR_REC_W` is the width, `TOR_REC_FPS` the frames a second, `TOR_REC_CRF` and `TOR_REC_PRESET` x264's quality and speed (defaults 960, 30, 24, `medium`).
  - `TOR_HZ` is gamescope's refresh (default 60). The game still runs at 60 fps. At 60 Hz two of its frames can fall in one refresh, and one is lost: a turn of 381 game frames gave 332 in the clip. At 120 Hz it gave at least 369 (2026-12-10).
  - At `TOR_REC_FPS=60` every frame gamescope hands over is taken as it comes and shown for 1/60 s. They arrive unevenly, and timing them by the clock (`videorate`, still used at other rates) repeated some and dropped others. A missed frame makes the clip that much shorter.
  - Don't set `min-buffers` on `pipewiresrc`: 16 killed gamescope's video node until the next start. And never run `pipewiresrc` with an empty `path`: it opens the default camera, the webcam. `rec` stops when the node is missing.
  - Smooth movement needs an eased stick: many small `stick R X 0` / `wait 16` steps, not one jump. A Free Turn starts past half stick and its speed grows with the square of the lean; 0.8 is an unhurried turn (about 65 degrees a second).
- `--shot NAME` saves `analysis/harness/NAME.png` scaled to 960 px wide, which is enough to read menus. `--full NAME` keeps it at 1920×1080. Logs, including Proton's `steam-1451090.log`, also go to `analysis/harness/`, which is gitignored.
- `pad` returns only once every command has been played, so a screenshot taken after it never races the input.
- Pad commands, listed in full in `tools/harness/vpad.py`:
  - `tap BTN [MS]`, `down BTN`, `up BTN`
  - `stick L|R X Y` (each -1 to 1, Y +1 is down)
  - `trig L|R V`, `wait MS`, `neutral`
- Button names use the Xbox layout, because the game shows Xbox prompts. The design's PlayStation names map like this:
  - Cross = `a`, Circle = `b`, Square = `x`, Triangle = `y`
  - L1/R1 = `lb`/`rb`, L2/R2 = `lt`/`rt`, L3/R3 = `l3`/`r3`, Select = `back`
- To give the game extra environment variables on start, use `flatpak-spawn --host env TOR_ENV="NAME=value" tools/harness/tor.sh start`.
- The screen is 1920×1080. `flatpak-spawn --host env TOR_W=1280 TOR_H=800 tools/harness/tor.sh start` gives the Steam Deck's 1280×800 instead (ticket 83).
- To test the mod, copy `build/dinput8.dll` into the game folder; no override is needed. Delete it afterwards to leave the game stock. Details are in [mod.md](mod.md).

## From launch to a Battle (about 2 minutes)

1. Run `start`, then wait about 20 s. Boot shows the logos, an auto-save notice and the intro movie. A press of `a` skips the movie only once it is playing, so if the title isn't up yet, wait and press `a` again.
2. Title screen: Load Game is preselected when saves exist. Press `a` to open the list, where save 001 is preselected because it's the newest. Then press `a`, `a` (Yes) and `a` (to dismiss "Load complete").
3. Almorica Castle stronghold screen: press `left` to put the cursor on "The Gates of Almorica", then `a`.
4. Pre-battle scene: press `start` then `a` to skip it. The "Vanquish Bapal!" objective banner follows; press `a`.
5. The guest knights (Gildas, Canopus, Mirdyn, Lanselot, Warren) each give a tutorial line on their first turn. These lines can't be skipped with Start, so press `a` until they stop, about 20 presses with 2 s waits. Enemy turns follow.
6. Denam's turn comes up with the command ring (Move, Act, …) open. The game is now Awaiting Input. Press `b` once for the free cursor.

## To Golyat's Battle, from a New Game (about 3 minutes)

Golyat (`bg000_01_c1_t00`, Chapter I's first Battle) comes before test save 001, so it is reached from a New Game that is never saved, as tickets 05, 13, 16, 40 and 44 did. No save is loaded or written on the way: the first autosave comes later, on the world map.

`tools/harness/golyat.sh` does it all after `tor.sh start`, by keyboard, and ends with the command ring open on Denam's turn 1 (ticket 96; `BackSpace` gives the free cursor). By hand, on the pad:

1. Title: `up`, `a` (New Game). Then about 45 presses of `a`, 1.5 s apart, through the opening text and the tarot questions.
2. The opening credits run over Golyat at night: `start`, `a` skips them. "Chapter I" follows.
3. The scene in the ruined house, then the one on Golyat's quay: `start`, `a` each.
4. The "Target: Lanselot" banner: `a`. Then `a` through the tutorial boxes until Denam's turn. The last presses usually land in Move: `b` backs out to the command ring, `b` again for the free cursor.
5. The Battle is Awaiting Input on Denam's turn 1. It holds 16 bushes and 5 crates (map objects), no barrel and no sign: two crates by Denam's start, three by the water to the far left (`d-pad` down from Denam's start).

To go on to the Gates of Almorica without loading 001: move Denam toward Lanselot's group and End Turn (from the free cursor, `y` opened the battle menu there, not the ring: its last entry, Focus Active, then `a` on Denam opens the ring); the Battle ends by script. Skip the first scene after it (`start`, `a`); the second can't be skipped, so press `a` through it; choose "1. I would". On the world map, `up` puts the cursor on Almorica Castle, `a` travels there. **This travel autosaves:** `GAME-00000000.SAV` and `SYSTEM-00000000.SAV` change (ticket 44). Back up the save folder first; whether to put the two files back afterwards is the user's call (it writes into the Steam Cloud folder again). At the stronghold, `left`, `a` enters the Gates of Almorica.

Winning the Gates is slow: one round of turns, with the guest knights' tutorial lines, takes about 3 minutes of presses, and no memory shortcut has been found (ticket 44 looked for Bapal's HP and didn't find it stored as plain numbers). Stop a session there with `tor.sh stop`: a Battle can't save, and the System Menu's Return to Title quick-saves.

## The test save

- Tactics Ogre Reborn has no fixed save slots. Saves form a list, and each "Create New Save" adds a numbered entry. So the rule "use only the last slot" can't apply literally. Instead, the test save is entry **001**, the first one created on this account.
- The user's own saves will be 002 and later. The game's autosave (marked AUTO) belongs to the game.
- The test save sits at the Almorica Castle stronghold, just before its first battlefield. Strongholds are the only place where saving right before a Battle is possible.
- Files are in the Proton prefix at `drive_c/users/steamuser/Documents/My Games/Tactics Ogre Reborn/Steam/<steamid>/`:
  - `GAME-00000001.SAV` is the test save.
  - `GAME-00000000.SAV` is the game's autosave.
  - `SYSTEM-00000000.SAV` holds the options.
- To remake the test save:
  1. New Game. Press `a` through the tarot questions. Skip every scene with `start` then `a`.
  2. In the first Battle, move Denam toward Lanselot's group and Wait. The fight ends by script.
  3. Choose "I would", then go to Almorica Castle on the world map.
  4. On the stronghold screen, press `start`, then Data › Save, and overwrite 001.

## Controls in a Battle

The full survey, with keyboard and mouse, is in [camera-survey.md](camera-survey.md). In short:

| Input | In a Battle |
|---|---|
| Left stick | Pans the camera. The cursor stays where it is. |
| Right stick left/right | Steps between the three Preset Views: Bird's-eye (left), Default, Bird's-eye (right). |
| Right stick up/down | Steps between the three zoom levels. |
| D-pad | Moves the cursor. In the Default View, up goes up-right on screen; in a Bird's-eye View, up goes straight up. |
| L3 | Toggles fast-forward (the ▶▶ icon at top right). |
| R3 | Cycles the HP bar display. |
| LB / RB | Previous / next unit in the turn order. |
| LT | Chariot Tarot. It isn't unlocked at Golyat, at the test save or on the Gates of Almorica's third turn (ticket 44), so it does nothing there. It opens after the Gates are won at the earliest. |
| RT | Opens "Examine all units". |
| Y | Opens the active unit's command ring. |
| Back | Help mode. |
| Start | With the free cursor: the battle menu (Unit List, Friendly Unit List, Terms of Victory, HP Bars, Camera, Speed, System Menu, Focus Active). In story scenes: Skip. |

## Gotchas

- **Plain background processes die.** Anything `flatpak-spawn --host` leaves running in the background is killed when it returns, even under `setsid`. That's why `start` runs the game and the pad as transient systemd user units (`tor-harness`, `tor-vpad`). Stopping those units kills everything they started.
- **gamescope must use the NVIDIA GPU.** Otherwise, on this laptop, gamescope composites on the Intel GPU and segfaults in `anv_AllocateMemory` when it imports the frames the game rendered on the NVIDIA GPU. `tor.sh` passes `--prefer-vk-device 10de:2f58`.
  - The same crash comes back if the NVIDIA GPU has stopped answering. On 2026-12-05 the driver logged out of memory (`NV_ERR_NO_MEMORY`, 13:10) a minute after a test session, then failed every call (`rpcSendMessage failed`). `nvidia-smi` said "No devices were found", and gamescope crashed about 30 s into every start. Only a reboot fixes it. Before a session, check `flatpak-spawn --host nvidia-smi`; if it can't see the GPU, tell the user instead of starting.
- **The game starts outside Steam's launcher.** `start` runs the game through Proton Experimental inside Steam Linux Runtime 4, with the Steam client running and `SteamAppId` set. This leaves the user's Steam launch options untouched. Steam still records the session.
- **`/dev/uinput` needed no permission change.** It is already writable by the user through a seat ACL.
- **The pad must exist before the game starts.** `start` creates it first, so Wine registers it at boot.
- **Saving is limited.** A Battle can't be saved: its System Menu has only Options and Exit Game. Saving works on the world map and on stronghold screens.
- **Blind A presses at the stronghold can make a save.** On the stronghold screen, Start opens the menu, and repeated A goes Data › Save › Create New Save. Ticket 11 created `GAME-00000002.SAV` this way, when one press too many on the title shifted every later press by one step. Take a screenshot of the stronghold screen before pressing `left`, `a`, then `start`. Only run the long A loop once the Battle's objective banner has shown. Hash the save folder before and after every session.
- **Don't quit during the save icon.** The game warns against shutting down while the save icon shows. Don't run `stop` straight after saving; wait a few seconds.
- **Screenshots can't go in a subfolder.** `--shot NAME` must be a plain name: `tor.sh shot` fails if `analysis/harness/NAME` points into a folder that doesn't exist.
- **The title screen times out.** Left idle on the title for a while, the game replays the intro movie. Press `a` to skip back to the title.
- **Options tabs use the triggers.** In Options, LT/RT switch tabs; LB/RB do nothing.
- **Menus remember their cursor.** The battle menu reopens on the last entry used, so count moves from there, or screenshot before pressing `a`.
- **The game may ignore the virtual pad.** On 2026-12-09 (right after the user had played) Steam Input made its own virtual pad from the harness's (`28de:11ff`, "Microsoft X-Box 360 pad 0" in `/proc/bus/input/devices`), and the game took no pad input at all, not even on the title menu; `SDL_GAMECONTROLLER_IGNORE_DEVICES=0x28de/0x11ff` in `TOR_ENV` didn't help. The mod's own pad read still saw the harness's pad, so Camera Mode on the pad could be tested. The game was driven by the keyboard instead: `tor.sh xdo keydown KEY sleep 0.15 keyup KEY` (a plain `tor.sh key` is too short for the game's menus). Return confirms and skips a movie, W moves up a menu, Escape opens an event scene's Skip, BackSpace cancels. Ticket 83's `analysis/ticket83/to-battle.sh` drives New Game to Golyat that way.
- **x11grab records black.** The game presents through Vulkan straight to gamescope, so `rec` reads gamescope's PipeWire video node instead.
