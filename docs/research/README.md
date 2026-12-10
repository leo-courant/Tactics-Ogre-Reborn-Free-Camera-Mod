# Turning a battle camera that was never meant to turn

A case study of the Tactics Ogre: Reborn free-camera mod and its map editor.

Work covered: 2026-11-27 to 2026-12-10, 253 commits and 98 tickets. The first public release was not out yet when this was written.

**Contents:** [Summary](#1-summary) · [The problem](#2-the-problem) · [How the game was studied](#3-how-the-game-was-studied) · [What was found and built](#4-what-was-found-and-what-was-built) · [The map editor](#5-the-map-editor) · [The workflow](#6-the-workflow) · [How results were checked](#7-how-the-results-were-checked) · [What failed](#8-what-failed-or-was-dropped) · [Limits](#9-limits-and-open-questions) · [Reproducing it](#10-how-to-reproduce-it)

## 1. Summary

**The question.** Tactics Ogre: Reborn shows its battles from one fixed angle. Can a mod let the player turn the camera all the way round, and still have every map look solid?

**The answer.** Mostly yes. About twenty maps were run in the game, and their turned views can be played on and look solid apart from the faults listed in section 9. It took three kinds of work:

- **Rules** that run while the game plays. They build the missing backs of walls and cliffs, turn the characters' pictures, and fade walls that stand in the way.
- **A map editor**, in which one person corrected by hand what the rules got wrong.
- **Checks over every map file**, so that a fix for one map did not quietly break another.

**Main results:**

- The camera turns freely around the whole circle and tilts from 30° to 45° ([ADR 0007]).
- The rules fill in the missing walls of all the game's 394 map files: 372,637 pieces in an early count ([ticket 16]). The rules have changed since.
- The author has marked 214 of 243 battle maps as finished in the editor. 182 of those 243 have hand-painted tiles.
- Fading walls cuts the ground hidden in turned views from 34.0% to 15.2% on average, measured offline on 266 maps ([ticket 74], [ticket 82]).
- The mod contains no file, picture or code from the game ([ADR 0001]).

**The main lesson** is about the limits of automatic rules. They gave every map a good start. But they could not decide what looks right, and the more they were tuned against a number, the worse some maps looked. Sections 5 and 8 show how.

In this document "the author" is the person who started the project, made its decisions and painted the maps. The tickets call them "the user". "Agents" are sessions of Claude, an AI model, that wrote most of the code and ran most of the checks.

## 2. The problem

A battle in this game takes place on a **battle map**: a small 3D landscape built on a square grid. Each square is a **cell**, and heights go up in **steps**. The camera looks down on it at a slant. The project calls this fixed angle the **Default View** (every project term is in the [glossary]).

![A battle at a castle, seen from the game's own angle. Every wall, step and cliff looks solid.](pictures/game-default-view.jpg)

*Figure 1. The Default View at the castle of Almorica, the project's main test map. Look at the castle wall at the top left and the stone steps: everything looks solid.*

Because the camera never turns, the people who made the maps could leave out everything it never sees. The project calls these missing faces **Hidden Sides**: the back of a wall, the far side of a step, the outer edge of the map. Turn the camera and three things go wrong:

1. **Holes.** Walls vanish and the ground floats in strips, because the faces that should be there don't exist.
2. **Characters face the wrong way.** A character is a flat picture that always faces the camera. The game picks the picture for one camera angle only.
3. **Walls stand in the way.** The maps rise toward their back, so from the front little is hidden. From behind, the castle stands between the player and the battle.

![Two game pictures of the same castle turned by 180 degrees. On the left the castle is missing and the ground is in floating strips; on the right the castle and steps are solid.](pictures/game-turned-180.jpg)

*Figure 2. The same battle turned by 180°. Left: the game's own map. The castle is gone; only its torches and a few floating tops remain. Right: with Hidden Sides added. The castle's back is solid, and now it hides part of the battlefield, which is the third problem.*

The third problem can be measured. A count over 266 distinct battle maps found that the Default View hides 11.1% of the ground. Views turned by 90°, 180° and 270° hide 40.8% on average ([ticket 49]).

## 3. How the game was studied

The project set itself these limits. They are precautions, not a legal opinion.

- **Only the author's own copy** of the game was used, the Steam version for PC.
- **The program file is never changed.** The game's code is wrapped in Steam's copy protection. The wrapper was removed only from a private copy, used for reading and kept out of the repository. The mod itself is a separate file that the normal game loads at start, and it finds its places in the running game by their byte patterns ([ADR 0001]).
- **No game files in the repository.** The tools read map files from the installed game and keep decoded copies in a folder that git ignores.
- **Saves are protected.** Test runs load one test save. The save folder's checksums are taken before and after each session ([testing guide]).

Agents ran the game through a **test harness**: scripts that start it without a window and without sound, press the buttons of a virtual game controller, and take screenshots ([ticket 01], [testing guide]). An agent could thus load a battle, turn the camera and look at the result.

Two exceptions. To see a map that the test save could not reach, its file was put in place of Almorica's map for one session, then the original was restored and its checksum checked. So tests did change a game file on disk for a short time; the mod never does. And one early session pressed buttons without looking at the screen and created an extra save and a new system file. The system file was restored from a backup, and the testing guide gained a rule against pressing blindly ([ticket 11]).

## 4. What was found, and what was built

### The camera

The game has three fixed views (the Default View and two from almost straight above) and three zoom levels ([camera survey]). Every frame, it computes one "view" from the camera's position and uses it for drawing, for the mouse and for placing the characters' pictures.

The mod hands that one computation a turned copy of the camera, and everything that depends on the view follows. Turning only the final picture was rejected, because the mouse and the characters would not have followed ([ADR 0002]).

The cost came later: other parts of the game assume that the camera has not turned, and each had to be found. At 180°, for example, scrolling the map corrected itself in the wrong direction and ran away to a distance of about 10<sup>14</sup> ([ticket 22]).

### The maps

The 394 map files turned out to be plain landscapes: one surface over the grid, holding the tops of the cells and the sides that face the Default View. Of the sides that face away, only 0.9% exist (3,877 of 411,543) ([battle maps]). Castles and houses are not separate objects. They are tall groups of cells.

That regularity made rules possible. When the game loads a map, the mod:

1. reads the map's surface from memory,
2. adds a face wherever a solid's far side is missing, placed so that a wall keeps its thickness,
3. gives each new face a picture borrowed from a nearby existing face,
4. asks the game to draw the new faces together with its own.

Nothing is stored per map, and no picture is shipped ([ADR 0003], [build log]). At 0° the game skips faces that point away from the camera, so the original view stays as it was.

A simpler idea was tried first: draw both sides of every face. But then a castle looks like an empty box seen from inside ([battle maps]).

### The characters

Each character is drawn in four directions. The mod swaps which of the four the game picks, according to how far the view has turned ([ADR 0004]). Between two directions the nearest one is shown. Bushes, rocks and braziers are flat pictures too, with a single direction; they are mirrored at 90° and 270° ([ticket 18]).

### Walls in the way

Two answers were kept.

- **Tilt.** The player can raise the camera from 30° to 45° ([ticket 65]). At 45° the turned views hide 28.1% of the ground instead of 40.8% ([ticket 49]).
- **The fade.** Walls, towers and houses that hide walkable ground are drawn half-transparent ([ADR 0008]). The mod finds them from the map's shape: groups of cells at least two steps above the ground around them, which the project calls **Pieces**. Hills and cliffs never fade, and nothing fades at exactly 0°. A character who is still hidden is drawn again, faintly, over whatever hides them.

![Two game pictures of a town turned by 270 degrees. On the left, roofs hide the streets; on the right, the houses are see-through and the streets and characters show.](pictures/game-fade.jpg)

*Figure 3. A hillside town in the game, turned by 270°. Left: no fade. Right: with the fade. Compare the streets behind the houses in the middle, and the characters at the left edge.*

### The safety rule

If a game update moves code that the mod needs, turning is switched off as a whole and the game plays as if the mod were not there. A half-working turned view was judged worse than none ([ADR 0009]).

## 5. The map editor

### Why rules were not enough

The rules close the holes, but they can only guess what a wall's back looks like. Some guesses were wrong: a cliff carried house windows, and the back of a castle copied its gate and banner from the front. Those two got better rules ([ticket 16], [ticket 14]), but other faults stayed, such as patches of earth on a stone wall.

On the project's second day the author looked at the results and changed direction ([ticket 19]):

> you will definitely not get 100% of the maps 100% correct. i think i have to use an editor to do all the maps myself, it will be faster and give a better result long term … happy to use what we have made as a base, and then i just iron out the details, like a paintbrush

Two decisions followed. The rules stay as the starting point but are no longer tuned for single maps. And a person finishes each map by hand.

![The same castle three times, turned by 270 degrees: with large holes, then closed with patches of yellow earth on the wall, then with an even stone wall with windows.](pictures/editor-three-stages.jpg)

*Figure 4. One castle (map `bg008_02`) turned by 270°, in the editor. 1: the game's own map, with holes. 2: closed by the rules; look at the yellowish patches of earth on the front wall. 3: after the author painted 710 tiles; the wall is stone all over, with windows and shields.*

### What it is

The editor is a web page served by a small program on the user's own computer ([editor guide]). It reads maps from the installed game and shows them in 3D. `make editor` starts it.

Its most important property is that it **runs the mod's own code**. Every brush stroke is sent through the same rules that run in the game, built from the same source file. So the editor shows the same faces that the mod will build.

![The editor: a panel with tools at the left, a castle in the middle with outlined tiles, and a grid of small wall pictures at the right.](pictures/editor-window.jpg)

*Figure 5. The editor with a paste in progress. Right: every tile this map uses, most used first. Left: the tools, and the copied piece of wall with its shields. Middle: the light blue outlines are tiles already painted. The green outlines show where the copy would land; the red ones hang over the wall's edge and would be skipped.*

The unit of work is the **tile**: one cell wide and one step high. The tools:

| Tool | What it does |
|---|---|
| Eyedropper | Takes the tile under the pointer, from any visible face |
| Brush, Fill, Eraser | Paints one tile, a whole wall, or gives tiles back to the rules |
| Select, Paste | Copies a rectangle of wall, such as a gate with its windows, and shows where it will land before placing it |
| Mirror, Turn, Full block | Flips or turns the tile; paints stone blocks that are two tiles tall as a pair |
| Tile pane, Atlas | Picks from the map's tiles, or from its whole sheet of pictures (its "atlas") |
| Base, Deepen | Shapes the underside of floating maps (see below) |
| Undo, Redo, Save | Saving is always a deliberate act |

Several of these were requests from the author once the editor was in use: the pane of tiles ([ticket 19]), copy and paste ([ticket 30]) and the Base tool ([ticket 48]).

Two limits keep the work safe. Only the faces that the mod adds can be painted, never the game's own. And an edit never holds an image. It says *which of the game's own tiles* a face should show.

### Keeping track of the maps

![A grid of map pictures with their names, each marked done with its number of painted tiles. The top line reads 243 battle maps, 214 done, 88% done.](pictures/editor-maps-list.jpg)

*Figure 6. The list of maps. Each card is one map, with its picture, its number of painted tiles and its "done" mark. The line at the top gives the progress on 2026-12-10. The red note is the author's mark for a hole still to look at.*

Many of the 394 files are the same landscape at night or in another season. They hold 308 different surfaces, which make 287 maps. Some of those never host a battle, and the list hides them ([editor guide]). Maps that match share one card and one edits file.

How to share them was settled by a refusal. The first version asked the author to open and save each older file again. The answer was "imagine when it will be 60 instead of 6" ([ticket 24]). Since then the sharing is worked out when the mod is installed, and no painted file is ever rewritten by a tool.

### From the browser to the game

```mermaid
flowchart TD
    G["Map files in the installed game"] --> S["Editor's local server"]
    R["The mod's rules (hidden_sides.c)"] --> S
    S <-->|"faces to show / tiles painted"| B["Editor page in the browser"]
    B -->|"Save"| E["mod/edits/*.txt, kept in git"]
    E --> C["Check, then export (meshes.py)"]
    C --> D["Folder beside the mod in the game"]
    D --> M["The mod, when a map loads"]
    R --> M
    M --> P["The game draws its map and the new faces"]
```

*Figure 7. The path of an edit. The rules appear twice, on the way to the browser and on the way to the game, and both are the same code.*

A saved edit is a line of text. This is the example from the [editor guide], cut short:

```
mesh 9810 cc27940e          which map: its number of points, and a checksum
-x 1 5 18 side +x 2 5 18    the tile at this place shows that side tile
-x 1 5 17 top 5 5 r2        this one shows the top of cell 5,5, turned twice
foot 8 4 -5                 a floating column ends at this step
done                        the author marked the map finished
```

The first line is how the mod recognises a map. It never sees a file name, only the surface that the game has loaded, so it compares the number of points and a checksum.

The installer first checks every edits file with a check that also runs the mod's own reader. It then writes the copies that the game will read. The game's first test of this path was small: 23 tiles painted at Almorica. The mod's log reported "23 painted tiles applied, 0 found no new face", and the game built exactly as many points as the editor had ([ticket 19]).

The export also writes **masks**. Some of the game's tiles have transparent parts, such as the gaps between leaves or the ragged foot of a cliff. If the rules put such a tile in the middle of a wall, the sky shows through. A mask is a small file that says which parts of a map's pictures are transparent, one bit per dot, so that the rules can avoid those tiles ([ticket 46]). Computing it needs the picture sheet, which the mod does not read, so it is prepared in advance.

By 2026-12-10, [`mod/edits/`][edits] held 248 files with 41,945 painted tiles, 241 of the files marked done. These counts come from the files themselves. They are higher than figure 6's because they also include files for maps that the list hides.

### Shaping the floating maps

Twelve maps (`bg111_01` to `bg111_12`) are ruins that hang in the sky. Here the question was not only which tile to show, but what shape the underside should have, since the game never drew it.

![Three pictures of a ruin in the sky: the game's own view with ragged floating stairs; a heavy block with a flat bottom; and a thin, stepped ruin with sky beneath it.](pictures/sky-map-shape.jpg)

*Figure 8. Map `bg111_10`. 1: the game's own view, with sky between the parts. 2: turned by 90°, as the rules built it before: closed everywhere, and a block. 3: turned by 90°, as it is now, after a new rule and the author's own cuts. Pictures 1 and 2 are offline renders from [ticket 58]; picture 3 is from the editor.*

The author described the difference as one "between a solid staircase built on a solid wall and a floating staircase which doesn't have a wall underneath" ([ADR 0006]). So now:

1. The rule lets each column hang only as deep as that map's own columns usually do.
2. Each column ends in the game's crumbling-rock tile.
3. The author cuts columns shorter with the **Base** tool, or longer with **Deepen**.

![A close view of the ruin. A yellow wireframe box marks the part of one column that a click would remove.](pictures/editor-base-tool.jpg)

*Figure 9. The Base tool on the same map. The yellow box is the part of one column that a click would take away. Pink outlines mark blocks already cut; light blue ones mark painted tiles and blocks made deeper.*

This map was then run in the game and compared with a picture made offline from the same edits file. At the angles checked, the shapes matched ([ticket 60]).

![The same part of the ruin twice: an offline picture on yellow, and the game's picture with characters and a cloudy background. The walls and the hanging column of water are the same.](pictures/editor-and-game.jpg)

*Figure 10. Left: the offline picture of the edits file. Right: the game. Compare the lower edge of the wall and the length of the water column, which the author had set by hand.*

## 6. The workflow

One person directed the project and AI agents did most of the building. The tickets and records in the repository carried what was learned from one agent to the next.

- **Tickets.** Each piece of work is a text file that says what to build, what blocks it and how to tell that it is done. Agents write their findings and measurements into it ([the tickets][tickets]).
- **Decision records** (ADRs) keep each large decision, its reason and the rejected options ([the records][adrs]).
- **A glossary** gives each idea one name, with a list of names to avoid ([glossary]).
- **Question sessions.** When a wish was still vague, an agent asked the author questions one after another before anything was built ([ticket 57], [ticket 58]). The answers became records and tickets.

```mermaid
flowchart TD
    W["The author's wish, or a fault seen in play"] --> T["Ticket"]
    T --> A["One agent builds it"]
    A --> O["Offline check over every map"]
    O --> P["Page with pictures"]
    P --> V{"The author's verdict"}
    V -->|"picks, or accepts"| I["In the game: build, run, compare"]
    V -->|"not right"| T
    I --> N["Findings written in the ticket"]
```

*Figure 11. The usual path of a change in how the maps look. Small fixes skipped the picture page.*

A main session, the **dispatcher**, gives each ready ticket to one agent and checks the result against the files before it reaches the author. Only one agent at a time may change the mod's code or run the game. Work on the editor and offline studies run beside it ([dispatcher's instructions]).

**The author decided** the goals, every question of looks, when something was finished, and when to stop. They painted the maps. **Agents did** the study of the game, the code, the measurements, the picture pages and the records.

**What worked:**

- **One choice per page.** The author asked for "small aspects one after another" instead of whole combinations. The design of the fade became five questions, answered one at a time ([ticket 69]).
- **The same scene for every option,** so that only the thing in question changes.
- **A measurement over all maps** beside the pictures, to show what a choice costs elsewhere.

![Four versions of the same castle scene: walls as thin outlines, then at 10, 25 and 50 percent.](pictures/workflow-pick.jpg)

*Figure 12. Four of the five options from one page of ticket 69: how strongly should a faded wall still be drawn? Red figures stand for characters, the yellow tile for the cursor. The author picked 50%. These are offline pictures, not the game.*

**What did not work:**

- **Pages that showed the wrong thing.** One page's pictures did not show a fix that worked, and the author answered "there's no difference between the before and after" ([ticket 25]). The editor also showed a set of indoor rooms with the wrong pictures. The author painted nine of them before anyone knew, and that work had no use ([ticket 40]).
- **Rounds without a clear question.** The floating maps went through eight rounds of pages ([ticket 34]), and the result was later rejected (section 8).
- **Confident mistakes.** An agent mixed up two drawing settings, and the next tickets built on it. It came out only when an offline picture drawn with the same mistake matched a fault seen in the game ([ticket 73]).

## 7. How the results were checked

Checks went from cheap to expensive. Most ran **offline**, without the game: the mod's rules are compiled as a normal program and given map files ([build log]).

| Check | Recorded result |
|---|---|
| Rules run on all 394 map files | 372,637 pieces built and the slowest map 46 ms, in that early count ([build log]) |
| Does a change touch only what it should? | For the Deepen tool: 796 of 796 outputs the same, byte for byte ([ticket 60]) |
| Offline rules against the game | Almorica: same faces, and the same number of points with painted tiles ([ticket 19]) |
| See-through tiles up the walls of ground maps | 422 tiles, reduced to 10 ([ticket 46]) |
| Fade: maps with see-through gaps of 1% or more | 241 of 266, reduced to 34 ([ticket 76]) |
| Fade: cursor cells that see a wall blink in a full turn | 21.5%, reduced to 3.3% ([ticket 76]) |
| Fade: offline version against the mod's code | No difference in 18,886 decisions ([ticket 82]) |
| Speed while turning, on the floating map that is hardest for the fade | 59.9 to 60.2 frames a second ([ticket 78]) |
| One part broken on purpose, in each of 14 test builds | The game starts; turning goes off when a needed part is missing ([ticket 84]) |

Offline checks have a blind spot: they cannot show what only the game does. The author noticed a missing wall at the first battle's map in normal play. The mod had sent the face to the game, but the game draws nothing on the map's zero edge or beyond it. The walls now stand 1/256 of a cell further in ([ticket 95]).

Another fault took longer. The unit icons in the turn order sometimes vanished for the rest of a session, and a search through about 70 captures could not bring it back on purpose. The cause was the mod: to turn the characters it swaps their pictures by direction, and the icons use a picture that exists for two directions only. The icons went empty not at the turn but at the next change of unit, which is why the fault looked random. Animations that lack a direction are now left alone ([ticket 96]).

A smaller lesson: the same code gave 387 pieces for one map offline and 384 in the game. The offline program had been compiled for the newest processor features, which round slightly differently. Since then both are built the same way ([ticket 19]).

## 8. What failed or was dropped

The lessons given here are this document's own reading of the tickets and records.

**Quarter turns only.** At angles between the quarters a character has no fitting picture. On 2026-12-06 free turning was therefore removed, and the camera moved only in steps of 90° ([ADR 0005]). A day later the author looked at the older captures again, compared them with another game, Triangle Strategy, and brought free turning back ([ADR 0007]). *What it taught:* look at real pictures before removing something for how it should look.

**Closing every hole.** On the floating maps, agents counted the sky visible inside a map's outline and treated all of it as a fault. The number improved a great deal. But filling in mass always improves that number, and nothing measured shape. The islands became what the author called "large cubic brutalist maps" ([ticket 55], [ADR 0006]). *What it taught:* a check can be passed and still be the wrong check. Here the sky was part of the look.

**Rules tuned map by map.** Two tickets went into better rules for wall pictures ([ticket 16], [ticket 14]), and faults still remained. The editor replaced this work ([ticket 19]). *What it taught:* for a finite set of maps, a good start and a fast hand tool did more than another rule.

**Clever fades.** A see-through window around the cursor cut strange slots into walls. Fading only what hides the cursor or a character left the rest of the ground hidden. A plan to fade only the blocking part of a wall was refused ([ticket 77]):

> I just like the idea of just hiding things, honestly. As opposed to always calculating what should be transparent or not.

The final rule is simpler for the player: a whole wall fades when it hides walkable ground, wherever the cursor is ([ticket 81]). *What it taught:* a rule the player can foresee was worth more than one that hides as little as possible.

## 9. Limits and open questions

- **One person judged the looks.** Nobody else's opinion, and no test by another player, is recorded.
- **Few maps were run in the game.** Every map file went through offline checks, but the tickets and captures show only about twenty maps in the game itself.
- **The maps are not all finished.** 29 of the 243 battle maps are not marked done, and 9 carry a note about holes. Shaping the twelve floating maps is still open ([ticket 61]).
- **Turning is for battles only.** 39 map files are indoor rooms made of painted pictures. The view never turns there, and the mod leaves them alone ([ticket 40]).
- **Only Linux was tested.** Windows and the Steam Deck have not been. The release play test is an open ticket ([ticket 92]), and one common controller is untested when read directly, without Steam's help ([ticket 17]).
- **One game version.** The mod was checked on one build of the game. An update can switch turning off until the mod is adapted.
- **"Walkable" is approximate.** The fade counts every cell that has a top, whether or not a character can reach it.
- **Some characters stay hidden.** Hills do not fade, nor do very wide buildings. The faint second drawing is the only help there ([ticket 79]).
- **Not recorded:** the hours spent, the cost of the agents, and how long the painting took. This document therefore makes no claim about effort saved. Other mods and tools were not studied for a comparison.

## 10. How to reproduce it

You need your own copy of the game on Steam, Linux, git, Python 3, a browser with an internet connection (the editor page loads its 3D library from the web), and the Zig compiler 0.17.1 ([mod guide]).

1. **Look at the maps.** Clone the repository and run `make editor`. It finds the game in your Steam libraries. Open `bg008_02`, press 270°, and switch Hidden Sides off and on with H.
2. **Paint something.** Follow the [editor guide], section "For artists". Work on a branch, because Save writes to `mod/edits/`, where the author's maps are.
3. **Run the rules offline.** `tools/hstest/run.sh` runs them without the game. `tools/mapview/mapview.sh` draws a map at any angle ([mapview guide]).
4. **Try it in the game.** `make install` builds the mod and copies it into the game folder with the painted maps. `make uninstall` removes both. Back up your saves first, and read the [testing guide] before you automate anything.

To learn how it works, read in this order: the [glossary], the [decision records][adrs], [battle maps], the [build log], then the [editor guide].

A clone does not hold everything. The work folder with test pictures, decoded maps and picture pages stays out of git because it contains game data, so many pictures named in the tickets cannot be opened. The pictures in this document are the exception. They show the game's art, which belongs to its owners; the mod is not affiliated with Square Enix.

[ADR 0001]: ../adr/0001-stock-exe-runtime-mod.md
[ADR 0002]: ../adr/0002-yaw-through-the-game-camera.md
[ADR 0003]: ../adr/0003-hidden-sides-generated-from-the-loaded-map.md
[ADR 0004]: ../adr/0004-unit-facing-by-rotating-the-sprite-direction-tables.md
[ADR 0005]: ../adr/0005-quarter-turns-only.md
[ADR 0006]: ../adr/0006-sky-maps-floating-staircase-shaped-by-hand.md
[ADR 0007]: ../adr/0007-free-turning-as-in-triangle-strategy.md
[ADR 0008]: ../adr/0008-walls-and-houses-fade-by-pieces.md
[ADR 0009]: ../adr/0009-turning-is-all-or-nothing.md
[adrs]: ../adr/
[battle maps]: ../battle-maps.md
[build log]: ../hidden-sides-build.md
[camera survey]: ../camera-survey.md
[dispatcher's instructions]: ../../.claude/skills/tickets/SKILL.md
[editor guide]: ../../tools/editor/README.md
[edits]: ../../mod/edits/
[glossary]: ../../GLOSSARY.md
[mapview guide]: ../../tools/mapview/README.md
[mod guide]: ../mod.md
[testing guide]: ../testing.md
[ticket 01]: ../../.scratch/free-camera/issues/01-test-harness-and-test-save.md
[ticket 11]: ../../.scratch/free-camera/issues/11-packaging.md
[ticket 14]: ../../.scratch/free-camera/issues/14-hidden-sides-for-structures.md
[ticket 16]: ../../.scratch/free-camera/issues/16-hidden-side-textures-match-their-surroundings.md
[ticket 17]: ../../.scratch/free-camera/issues/17-camera-mode-for-directinput-controllers.md
[ticket 18]: ../../.scratch/free-camera/issues/18-map-objects-turn-with-the-camera.md
[ticket 19]: ../../.scratch/free-camera/issues/19-hidden-sides-paint-editor.md
[ticket 22]: ../../.scratch/free-camera/issues/22-left-stick-pan-runs-off-the-map.md
[ticket 24]: ../../.scratch/free-camera/issues/24-same-map-shares-one-card.md
[ticket 25]: ../../.scratch/free-camera/issues/25-edge-left-open-under-overhangs.md
[ticket 30]: ../../.scratch/free-camera/issues/30-copy-paste-a-rectangle-of-tiles.md
[ticket 34]: ../../.scratch/free-camera/issues/34-floating-bases-open-under-the-fringe.md
[ticket 40]: ../../.scratch/free-camera/issues/40-story-rooms-drawn-as-the-game-draws-them.md
[ticket 46]: ../../.scratch/free-camera/issues/46-half-transparent-tiles-up-the-new-walls.md
[ticket 48]: ../../.scratch/free-camera/issues/48-edit-a-floating-maps-base-in-the-editor.md
[ticket 49]: ../../.scratch/free-camera/issues/49-turned-views-blocked-by-the-back-walls.md
[ticket 55]: ../../.scratch/free-camera/issues/55-turned-sides-look-like-the-default-view.md
[ticket 57]: ../../.scratch/free-camera/issues/57-free-camera-grilling.md
[ticket 58]: ../../.scratch/free-camera/issues/58-hidden-sides-silhouette-grilling.md
[ticket 60]: ../../.scratch/free-camera/issues/60-base-tool-cuts-game-sides-and-deepens.md
[ticket 61]: ../../.scratch/free-camera/issues/61-shape-the-sky-maps-in-the-editor.md
[ticket 65]: ../../.scratch/free-camera/issues/65-slight-tilt.md
[ticket 69]: ../../.scratch/free-camera/issues/69-samples-what-gets-out-of-the-way.md
[ticket 73]: ../../.scratch/free-camera/issues/73-faded-faces-hidden-by-the-ground-in-front.md
[ticket 74]: ../../.scratch/free-camera/issues/74-the-fade-checked-on-every-battle-map.md
[ticket 76]: ../../.scratch/free-camera/issues/76-side-caps-and-a-10-degree-hold.md
[ticket 77]: ../../.scratch/free-camera/issues/77-a-whole-piece-fades-its-far-side-too.md
[ticket 78]: ../../.scratch/free-camera/issues/78-the-fade-decision-on-the-sky-maps.md
[ticket 79]: ../../.scratch/free-camera/issues/79-buildings-wider-than-the-opening-stay-solid.md
[ticket 81]: ../../.scratch/free-camera/issues/81-walls-and-houses-fade-whenever-they-hide-walkable-ground.md
[ticket 82]: ../../.scratch/free-camera/issues/82-walkable-raised-ground-stays-solid.md
[ticket 84]: ../../.scratch/free-camera/issues/84-turning-is-all-or-nothing.md
[ticket 92]: ../../.scratch/free-camera/issues/92-release-play-test.md
[ticket 95]: ../../.scratch/free-camera/issues/95-hole-in-golyats-turned-view.md
[ticket 96]: ../../.scratch/free-camera/issues/96-turn-order-icons-missing.md
[tickets]: ../../.scratch/free-camera/issues/
