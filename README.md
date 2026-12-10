# Tactics Ogre: Reborn free camera

A mod for *Tactics Ogre: Reborn* (Steam, PC) that lets you turn the battle camera all the way round, and the map editor that was built to finish the sides of the maps the game never shows. **[How to install it](#how-to-install-it)** · **[The map editor](#the-map-editor)**

![Before and after: the same place in a battle, from the game's own view on the left, and with the camera turned by this mod on the right](docs/media/before-after.jpg)

*Left: the game's own view. Right: the same moment, with the camera turned. The houses in the way are see-through.*

## Why

The game shows its battles from one angled view, and two views from straight above. Behind every house and castle wall there is ground you can't see. The maps were also made for that one view only: turn the camera, and the backs of the walls and cliffs aren't there.

This mod turns the camera, and fills in what was missing.

## What it does

**Turn the camera freely.** Hold L2 and push the right stick, or hold Tab and move the mouse. The view stays where you let go.

![The camera turning all the way round the map Golyat](docs/media/free-turn.gif)

**Or a quarter turn at a time.** Hold L2 and flick the stick, or press R or T.

![The view of Golyat moving by quarter turns](docs/media/quarter-turn.gif)

**Walls and houses get out of the way.** In a turned view, those that hide the ground behind them turn half see-through. A character who is still hidden shows faintly through whatever is in front.

![Houses on Golyat turning half see-through as the view turns](docs/media/see-through-walls.gif)

**Raise the camera** to look over walls, from the game's 30 degrees up to 45.

![The camera rising from the game's normal height to a steeper view of Golyat](docs/media/tilt.gif)

**The maps have all their sides.** The mod builds the backs of walls and cliffs while the game runs, with the map's own textures. Most battle maps were then finished by hand, in [the map editor](#the-map-editor).

![Golyat from behind: the cliffs at the edge of the map, which the game never shows](docs/media/behind-a-wall.jpg)

**The rest follows the camera too.** Characters stand and face the right way at every angle, and the cursor keys follow the turned screen, so up is always up. Each battle starts from the game's own view, and story scenes play in it.

*The recordings above are all from one map, Golyat.* [Watch the longer clip on YouTube](https://www.youtube.com/watch?v=YOUTUBE_ID).

**See more:** [the gallery](docs/gallery.md) has other maps, before and after.

## The map editor

The mod fills in the missing sides by rules, and rules can only guess what the back of a castle looks like. So this repository also has an editor, to finish each map by hand. It's a page in your browser, running on your own computer. It shows the map in 3D, built by the same code that runs in the game.

![The same castle three times: with large holes, then closed with patches of earth on the wall, then with an even stone wall](docs/research/pictures/editor-three-stages.jpg)

*One castle, turned by 270 degrees. 1: the game's own map. 2: closed by the mod's rules. 3: after painting by hand.*

`make editor` starts it. It lists every battle map; pick one, and turn it to see it from every side:

![`make editor` run in a terminal, the editor opening in the browser with its list of maps, then a castle opened and turned all the way round](docs/media/editor/map-editor.webp)

You then paint the new sides with the map's own tiles: one at a time, a whole wall at once, or by copying a piece of wall with its windows. For the twelve maps that are ruins hanging in the sky, you can also shape the underside.

![The editor with a piece of wall being pasted: the tools on the left, a castle in the middle, the map's tiles on the right](docs/research/pictures/editor-window.jpg)

*Pasting a piece of wall. Green: where it will land. Red: what hangs over the edge and is skipped. Right: every tile this map uses.*

Each finished map is a small text file in [mod/edits/](mod/edits/). It says which of the game's own tiles goes where, and holds no pictures. The mod reads it when the game loads that map.

- **To paint maps yourself:** [the editor's guide](tools/editor/README.md#for-artists-clone-paint-commit-push). You need your own copy of the game.
- **How all this was found and built:** [the research document](docs/research/README.md) tells the whole story: the problem, the rules, the editor, the workflow with AI agents, the checks, and what failed.

## How to install it

You copy the mod's files into the game's folder, once. None of the game's own files are changed.

**You need** the Steam version of the game, 1.0.8.0 (build 15883459), and the mod's zip from its [Nexus Mods page](NEXUS_URL).

1. In Steam, right-click the game > **Manage** > **Browse local files**. This opens the game folder. On a Steam Deck, do this in Desktop Mode.
2. Copy everything in the zip into that folder. `dinput8.dll` must sit right beside `Tactics Ogre Reborn.exe`.
3. Start the game. The top left corner of the title screen says `Free Camera 0.9.0`: the mod is loaded.

![The title screen, with the small line Free Camera 0.9.0 in the top left corner](docs/media/version-notice.jpg)

**[The install page](docs/install.md)** has every step for a [Steam Deck](docs/install.md#on-a-steam-deck), [Linux](docs/install.md#linux) and [Windows](docs/install.md#windows). It also covers updating and uninstalling.

### Where it has been tested

This is a beta, version 0.9.0.

| System | |
|---|---|
| Linux | Tested, with Proton Experimental |
| Steam Deck | Not played on yet. It runs the game through Proton too. |
| Windows | Not tested yet. It should work the same way. |

### Controls

They work in a battle while the game is waiting on you.

| | Controller | Keyboard and mouse |
|---|---|---|
| Turn freely | Hold L2 (LT), hold the right stick left/right | Hold Tab, move the mouse left/right |
| Quarter turn | Hold L2, flick the right stick left/right | R / T |
| Raise or lower the camera | Hold L2, right stick up/down | Hold Tab, move the mouse up/down |
| Zoom | Hold L2, D-pad up/down | Hold Tab, mouse wheel |
| Back to the game's own view | Hold L2, press L3 | F (at any time) |

You can change the buttons, keys and speeds in `tor-free-camera.ini`, which the mod writes into the game folder the first time you start the game with it. See [Changing the speed](docs/install.md#changing-the-speed).

## Troubleshooting

| Problem | Fix |
|---|---|
| No `Free Camera` line on the title screen | Check that `dinput8.dll` is right beside `Tactics Ogre Reborn.exe`. On Linux or a Steam Deck, the game may need [a launch option](docs/install.md#linux). |
| The line says that parts are off | The game was probably updated. Look for a newer version of the mod. |
| Holding L2 does nothing on a PlayStation controller | Turn Steam Input on for the game, in its Properties > Controller. |
| A wall looks plain or patchy from behind | A known limit: some maps aren't finished yet. |
| Another mod also has a `dinput8.dll` | The two can't be installed together yet. |

The install page has [the full list](docs/install.md#when-it-doesnt-work).

## More details

- **Building and installing from source:** [docs/mod.md](docs/mod.md). `make` lists the shorthands.
- **What changed in each version:** [CHANGELOG.md](CHANGELOG.md).
- **Words used here:** [GLOSSARY.md](GLOSSARY.md). **Design decisions:** [docs/adr/](docs/adr/).

## Legal

- This is an unofficial fan project. It is not affiliated with or endorsed by Square Enix. *Tactics Ogre* is a trademark of Square Enix, and the game and all of its content belong to their owners.
- The mod holds only its own files: no code, pictures or data from the game. The game's files are never in this repository either: the mod and the editor read them from your own copy. The pictures and recordings in `docs/`, and two screenshots the test scripts compare against, are the only game images here.
- The mod never reads or writes your saves.
- The mod's code was written with Claude, an AI made by Anthropic, under the author's direction. The code and the documents are under the [MIT License](LICENSE).
