# How to install the mod

At the end of this page, Tactics Ogre: Reborn starts as usual, and you can turn the camera in its battles. You copy the mod's files into the game's folder, once. None of the game's own files are changed.

**You need:**

- the Steam version of Tactics Ogre: Reborn, 1.0.8.0 (build 15883459);
- [the mod's zip](NEXUS_URL), `tor-free-camera-0.9.0.zip`.

**Go straight to your system, and follow only that part:**

- [On a Steam Deck](#on-a-steam-deck)
- On a computer: [Linux](#linux) or [Windows](#windows)

Then: [check that it works](#check-that-it-works), [controls](#controls), [changing the speed](#changing-the-speed), [updating](#updating), [uninstalling](#uninstalling), [when it doesn't work](#when-it-doesnt-work).

## On a Steam Deck

You copy the mod in from Desktop Mode, then play in Game Mode as usual. These steps haven't been tried on a Deck yet.

1. **Go to Desktop Mode.** Press the Steam button > Power > Switch to Desktop. There, Steam + X opens the on-screen keyboard.
2. **Get the zip onto the Deck,** one of these ways:
   - Download [the mod's zip](NEXUS_URL) with a web browser on the Deck. It usually lands in the Downloads folder.
   - Or copy it from a computer with a USB stick: plug the stick into the Deck (its port is USB-C, so you may need an adapter), open the stick in the file manager, and copy the zip to Downloads.
3. **Open the game folder.** Open Steam on the desktop. In your Library, right-click Tactics Ogre: Reborn > Manage > Browse local files. A window opens on the game folder. This works wherever the game is installed:
   - on the Deck's own storage, the folder is `/home/deck/.local/share/Steam/steamapps/common/Tactics Ogre Reborn`;
   - on a microSD card, it is on the card, under `steamapps/common/Tactics Ogre Reborn`.
4. **Copy the mod in.** In a second file window, open Downloads and double-click the zip. Press Ctrl+A to select everything in it, and drag it into the game folder's window.
5. **Check the folder.** `dinput8.dll` must now be right beside `Tactics Ogre Reborn.exe`, not in a folder of its own.
6. **Go back to Game Mode.** Double-click "Return to Gaming Mode" on the desktop.
7. **Start the game,** and look at the top left corner of the screen. If it says `Free Camera 0.9.0`, the mod is loaded. Go on to [Check that it works](#check-that-it-works).

**Only if that line doesn't show,** and the folder is right (step 5): close the game. On the game's page, choose the gear icon > Properties > General > Launch Options. Write this there, exactly as it is here, then start the game again:

```
WINEDLLOVERRIDES="dinput8=n,b" %command%
```

## On a computer

### Linux

Tested with Proton Experimental. Proton is what Steam uses to run the game on Linux.

1. **Download** [the mod's zip](NEXUS_URL).
2. **Open the game folder.** In Steam, right-click Tactics Ogre: Reborn > Manage > Browse local files.
3. **Copy the mod in.** Open the zip, select everything in it, and copy it into the game folder.
4. **Check the folder.** `dinput8.dll` must now be right beside `Tactics Ogre Reborn.exe`, not in a folder of its own.
5. **Start the game,** and look at the top left corner of the screen. If it says `Free Camera 0.9.0`, the mod is loaded. Go on to [Check that it works](#check-that-it-works).

**Only with Proton 9 or older, or if that line doesn't show** and the folder is right (step 4): close the game. In Steam, right-click the game > Properties > General > Launch Options. Write this there, exactly as it is here, then start the game again:

```
WINEDLLOVERRIDES="dinput8=n,b" %command%
```

With Proton 10 or newer, the default in current Steam, you shouldn't need it.

### Windows

Not tested yet. It should work the same way.

1. **Download** [the mod's zip](NEXUS_URL).
2. **Open the game folder.** In Steam, right-click Tactics Ogre: Reborn > Manage > Browse local files.
3. **Copy the mod in.** Open the zip, select everything in it, and copy it into the game folder.
4. **Check the folder.** `dinput8.dll` must now be right beside `Tactics Ogre Reborn.exe`, not in a folder of its own. Windows may hide the ends of the names, and show them as `dinput8` and `Tactics Ogre Reborn`.
5. **Start the game,** and look at the top left corner of the screen. If it says `Free Camera 0.9.0`, the mod is loaded. Go on to [Check that it works](#check-that-it-works).

## Check that it works

1. **On the title screen,** the top left corner says `Free Camera 0.9.0`. The line is already there while the logos show. It goes away once you load a save, or when a new game reaches Chapter I.

   ![The title screen, with the small line Free Camera 0.9.0 in the top left corner](media/version-notice.jpg)

2. **In a battle,** wait until you can move the cursor. Hold L2 (LT) and push the right stick left or right. The view turns, and stays where you let go. With a keyboard, press R or T for a quarter turn.
3. **To go back to the game's own view,** hold L2 and press L3 (press the left stick in), or press F on a keyboard.

If one of these doesn't happen, see [When it doesn't work](#when-it-doesnt-work).

## Controls

They work in a battle while the game is waiting on you.

| | Controller and Steam Deck | Keyboard and mouse |
|---|---|---|
| Turn freely | Hold L2, hold the right stick left/right | Hold Tab, move the mouse left/right |
| Quarter turn | Hold L2, flick the right stick left/right | R / T |
| Raise or lower the camera | Hold L2, right stick up/down | Hold Tab, move the mouse up/down |
| Zoom | Hold L2, D-pad up/down | Hold Tab, mouse wheel |
| Back to the game's own view | Hold L2, press L3 | F (at any time) |

A quick tap of L2 still does what L2 does in the game.

## Changing the speed

The settings are in `tor-free-camera.ini`, in the game folder. The file appears the first time you start the game with the mod.

1. Open the file.
   - **On a computer:** with any text editor, such as Notepad on Windows.
   - **On a Steam Deck:** in Desktop Mode, right-click it > Open With > Kate.
2. Change the number. A bigger number is faster. Write decimals with a dot: 0.5, not 0,5.

   | Line | What it sets |
   |---|---|
   | `stick_turn_speed = 120` | Turning with the stick |
   | `mouse_turn_speed = 0.25` | Turning with the mouse |
   | `stick_tilt_speed = 30` | Raising and lowering with the stick |
   | `mouse_tilt_speed = 0.1` | Raising and lowering with the mouse |

3. Save with Ctrl+S. If the game is running, it uses the new number within a second. If you go back to Game Mode on a Deck, the game uses it from its next start.

The file also sets the buttons and keys, and explains each line. To get every default back, delete the file and start the game again.

## Updating

On a Steam Deck, do this in Desktop Mode.

1. In the game folder, delete `dinput8.dll` and the folder `tor-free-camera-edits`.
2. Install the new zip like the first time. If asked, replace the old `README.txt`, `LICENSE.txt` and `CHANGELOG.txt`.

Keep `tor-free-camera.ini`: it holds your settings, and the new version goes on using them.

## Uninstalling

On a Steam Deck, do this in Desktop Mode. Delete these from the game folder:

- `dinput8.dll`
- `tor-free-camera.ini`
- `tor-free-camera.log`
- the folder `tor-free-camera-edits`
- `README.txt`, `LICENSE.txt` and `CHANGELOG.txt`

The game is then exactly as before. If you set the launch option, you can remove it too. Removing only the launch option doesn't uninstall the mod.

The mod never reads or writes your saves.

## When it doesn't work

| What you see | What to do |
|---|---|
| No `Free Camera` line on the title screen | Look in the game folder. If `dinput8.dll` is inside another folder, move everything from the zip up, beside `Tactics Ogre Reborn.exe`. On Linux or a Steam Deck, then set the launch option, and check that you wrote it exactly, quotes included. |
| Still no line, but there is a file `tor-free-camera.log` in the game folder | The mod did load. Please report it, with that file. |
| The line says that parts are off | The game was probably updated, and part of the mod can't find what it needs. Look for a newer version of the mod. Until then, the camera turns without some extras, or the game plays exactly as without the mod. |
| The line shows, but the camera doesn't turn | Try it in a battle, while you can move the cursor, and keep L2 held while you push the stick. |
| Holding L2 does nothing on a PlayStation controller | Turn Steam Input on: in Steam, right-click the game > Properties > Controller > Enable Steam Input. |
| A wall or building looks plain or patchy from behind | This is a known limit. The maps are being finished by hand. |
| A new speed changes nothing | Check that you saved the file, and that the number has a dot, not a comma. `tor-free-camera.log` says which line is wrong. |
| Another mod also has a `dinput8.dll` | The two can't be installed together yet. Keep only one. |

To report a problem, write on the mod's [Nexus Mods page](NEXUS_URL). Say which system you play on, which map and which angle, and add `tor-free-camera.log` from the game folder. Its first line shows where your game is installed, which can include your user name; you can blank that out.
