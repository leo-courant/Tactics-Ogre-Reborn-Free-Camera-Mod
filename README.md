# Tactics Ogre: Reborn free camera

A mod for Tactics Ogre: Reborn (Steam, PC) that lets you turn the battle camera all the way round. The game itself has one angled view and two views from straight above. With the mod, you can turn the angled view freely or a quarter turn at a time, and raise it a little to see over walls. **[How to install it](docs/install.md)**, on a computer or a Steam Deck.

![The camera turning all the way round the map Golyat](docs/media/free-turn.gif)

*Turn freely: hold the stick, and the view stays where you let go.*

| A flick of the stick makes a quarter turn | Raise the camera to see over walls |
|---|---|
| ![The view of Golyat moving a quarter turn to the next side](docs/media/quarter-turn.gif) | ![The camera rising from the game's normal height to a steeper view of Golyat](docs/media/tilt.gif) |

![Buildings on Golyat turning half see-through as the view turns](docs/media/see-through-walls.gif)

*Walls and houses that hide the ground behind them turn half see-through.*

All filmed on one map, Golyat. [Watch the longer clip on YouTube](https://www.youtube.com/watch?v=YOUTUBE_ID).

The mod also:

- fills in the sides of the maps that the game never shows, with the map's own textures;
- makes the cursor keys follow the turned screen, so up is always up;
- turns units so they stand and face the right way at every angle;
- starts each battle from the game's own view, and never reads or writes your saves.

## Status

This is a beta, version 0.9.0. It is made for the Steam version of the game, 1.0.8.0 (build 15883459).

- **Linux:** tested with Proton Experimental.
- **Steam Deck:** not played on yet. It runs the game through Proton too.
- **Windows:** not tested yet. It should work the same way.

Some walls and buildings may still look plain or patchy from behind. The maps are being finished by hand.

## Install

1. Download the zip from the mod's [Nexus Mods page](NEXUS_URL).
2. In Steam, right-click the game > Manage > Browse local files. This opens the game folder.
3. Copy everything in the zip into that folder. `dinput8.dll` must sit right beside `Tactics Ogre Reborn.exe`.
4. Start the game. A small line in the top left corner, `Free Camera 0.9.0`, tells you the mod is loaded.

On Linux, if you use Proton 9 or older, or if that line doesn't show, the game may also need a launch option.

The [install page](docs/install.md) has that launch option and every step, for [a Steam Deck](docs/install.md#on-a-steam-deck), [Linux](docs/install.md#linux) and [Windows](docs/install.md#windows). It also covers updating, uninstalling, the settings, and what to do when something goes wrong.

## Controls

They work in a battle while the game is waiting on you. On a controller, hold L2 (LT) to steer the camera; with a mouse, hold Tab.

| | Controller | Keyboard and mouse |
|---|---|---|
| Turn freely | Hold L2, hold the right stick left/right | Hold Tab, move the mouse left/right |
| Quarter turn | Hold L2, flick the right stick left/right | R / T |
| Raise or lower the camera | Hold L2, right stick up/down | Hold Tab, move the mouse up/down |
| Zoom | Hold L2, D-pad up/down | Hold Tab, mouse wheel |
| Back to the game's own view | Hold L2, press L3 | F (at any time) |

A PlayStation controller needs Steam Input on, which is Steam's default. You can change the buttons, keys and speeds in `tor-free-camera.ini`, which the mod writes into the game folder the first time you start the game with it.

## The map editor

The game leaves out the sides of its maps that its own camera never shows. The mod builds those sides by itself, and the map editor in this repo is for finishing them by hand. It is a page that runs in your browser, on your own computer. It shows a battle map in 3D, and you paint the new sides with the map's own tiles. Each painted map is a small text file in `mod/edits/` that says which tile goes where; it holds no pictures.

![The far edges of Golyat seen from behind, sides the game never shows](docs/media/behind-a-wall.jpg)

*Golyat from behind: the game never shows these sides, so the mod fills them in.*

## Working on the mod

- **Painting maps:** [tools/editor/README.md, "For artists"](tools/editor/README.md#for-artists-clone-paint-commit-push) covers what you need, starting the editor (`make editor`) and sending your maps in.
- **Building and installing the mod:** [docs/mod.md](docs/mod.md). `make` lists the shorthands.
- **Words used here:** [GLOSSARY.md](GLOSSARY.md).
- **Design decisions:** [docs/adr/](docs/adr/).
- **What changed in each version:** [CHANGELOG.md](CHANGELOG.md).

The game's own files are never in this repo: the editor and the mod read them from your own install.

## Licence

[MIT](LICENSE). Not affiliated with or endorsed by Square Enix. Tactics Ogre is a trademark of Square Enix.
