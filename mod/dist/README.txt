Tactics Ogre Reborn Free Camera @VERSION@
==========================================

Turn the battle camera all the way round in Tactics Ogre: Reborn (Steam, PC).
In a Battle, you can turn the view freely or a quarter turn at a time, and
raise it a little to see over walls. In a turned view, walls and houses that
hide the ground behind them turn half see-through, the sides of the map the
game never shows are filled in, and the cursor keys follow the turned screen.
Units stand and face the right way at every angle, and each Battle starts
from the game's own view.

This is a beta. If something looks wrong, please say so on the mod's page on
Nexus Mods, with your tor-free-camera.log (see TROUBLE?).

Made for the Steam version of the game, 1.0.8.0 (build 15883459). Tested on
Linux with Proton Experimental. The Steam Deck runs the game through Proton
too, but this beta hasn't been played on one yet. Windows should work the
same way, but hasn't been tested yet.


INSTALL
-------

1. In Steam, right-click Tactics Ogre: Reborn > Manage > Browse local files.
   This opens the game folder, which holds "Tactics Ogre Reborn.exe".
2. Open the zip, select everything in it, and copy it into that folder.
   dinput8.dll must end up right beside "Tactics Ogre Reborn.exe", not in a
   folder of its own. The folder tor-free-camera-edits holds the
   hand-painted sides of the maps (see KNOWN LIMITS).
3. Start the game, and look for the Version Notice (see IS IT LOADED?).

The zip has no settings file. The mod writes tor-free-camera.ini, your
settings, into the game folder the first time the game starts with it, and
tor-free-camera.log each time.

Linux and Steam Deck (Proton): with Proton 10 or newer (the default on the
Steam Deck and in current Steam), there is nothing more to do. With Proton 9
or older, or if the Version Notice doesn't show, set this in Steam >
right-click the game > Properties > General > Launch Options, exactly as
written here, then start the game again:

    WINEDLLOVERRIDES="dinput8=n,b" %command%

Windows: steps 1 to 3 are all there is. (Not tested yet.)

Steam Deck, step by step

  You copy the mod in from Desktop Mode, then play in Game Mode as usual.
  In Desktop Mode, Steam + X opens the on-screen keyboard.

  1. Press the Steam button > Power > Switch to Desktop.
  2. Get the zip onto the Deck, for example with a web browser in Desktop
     Mode. Downloads usually land in the Downloads folder.
  3. Open Steam on the desktop. In your Library, right-click Tactics Ogre:
     Reborn > Manage > Browse local files. A file window opens on the game
     folder. On the Deck's own storage that is

       /home/deck/.local/share/Steam/steamapps/common/Tactics Ogre Reborn

     (.local is a hidden folder, so Browse local files is the easy way
     there.) If the game is on a microSD card, the folder is on the card,
     under steamapps/common/Tactics Ogre Reborn.
  4. In a second file window, open Downloads and double-click the zip. It
     opens in Ark. Press Ctrl+A to select everything, and drag it into the
     game folder's window.
  5. Check that dinput8.dll is now right beside "Tactics Ogre Reborn.exe".
  6. Double-click "Return to Gaming Mode" on the desktop, and start the game.

  If the Version Notice doesn't show and you need the launch option above,
  you can set it in Game Mode too: on the game's page, the gear icon >
  Properties > General > Launch Options.


IS IT LOADED?
-------------

When the mod is loaded, the game shows a small line in the top left corner
of the logos and the title screen:

    Free Camera @VERSION@

It goes away once you load a save, or when a new game reaches Chapter I.
If you saw it, the mod is working.

If the line doesn't show:

1. Look in the game folder. dinput8.dll must sit right beside
   "Tactics Ogre Reborn.exe". If it's inside another folder (for example
   one named after the zip), move everything from the zip up into the game
   folder itself.
2. Is there a file tor-free-camera.log in the game folder?
   - No: the game didn't load the mod. On Linux or a Steam Deck, set the
     launch option (see INSTALL), check that you typed it exactly, quotes
     included, and start the game again.
   - Yes: the mod did load. Open the log (it's plain text) and see TROUBLE?.
3. Still nothing? Please report it on the mod's page, saying which system
   you play on and, if there is one, with tor-free-camera.log.

If the line reads like this instead (the number may differ):

    Free Camera @VERSION@: 2 parts off, the game may have updated.
    See tor-free-camera.log

then part of the mod couldn't find what it needs in the game, most likely
because a game update changed the game's code. The line stays up until your
first Battle. Then:

- If a part that turning needs is off, the camera doesn't turn at all
  until the mod is updated. The camera controls below do nothing, your
  buttons and keys reach the game as usual, and the game plays exactly as
  without the mod. (A half-working camera would show open walls and units
  facing the wrong way, so the mod doesn't offer one.)
- If only extras are off, the camera turns as usual, without them (for
  example, spell glows may show through walls).

tor-free-camera.log says which. A line starting "camera mode: off for this
session" means the camera won't turn, and the lines starting "parts:" name
the parts that are off. Look for a newer version of the mod, or report it
with the log.


UPDATE
------

1. Delete dinput8.dll and the folder tor-free-camera-edits from the game
   folder, so nothing of the old version is left behind.
2. Install the new version as above. If asked, replace the old README.txt,
   LICENSE.txt and CHANGELOG.txt.

Your tor-free-camera.ini stays as you left it: the zip doesn't hold one.
When a new version brings new settings, the mod adds them at the end of your
file, under a line "; added by" and the version, with their defaults and
explanations. It never changes a line you wrote.


UNINSTALL
---------

Delete these from the game folder:

    dinput8.dll
    tor-free-camera.ini
    tor-free-camera.log
    tor-free-camera-edits (the folder)
    README.txt, LICENSE.txt and CHANGELOG.txt (from the zip)

The game is then exactly as before. If you set the launch option above, you
can remove it too; on its own it does nothing. Removing only the launch option
does not uninstall the mod: delete dinput8.dll.

The mod never reads or writes your saves.


CONTROLS
--------

They work in a Battle while the game is waiting on you: moving the cursor,
choosing a destination, target or facing, and in the command menus. Story
scenes play in the game's own view, and your angle comes back afterwards.

Controller (Camera Mode: hold L2 / LT)
  Hold L2, hold the right stick left/right    Turn freely; the view stays
                                              where you let go
  Hold L2, flick the right stick left/right   Quarter turn (to the next of
                                              0, 90, 180, 270 degrees);
                                              flicks add up
  Hold L2, right stick up/down                Raise / lower the camera
                                              (from the game's 30 degrees
                                              up to 45); it stays there
  Hold L2, D-pad up/down                      Zoom
  Hold L2, press L3                           Reset Camera (turn and
                                              height back to the game's)
  Tap L2 quickly                              L2 as usual (Chariot Tarot)

  While L2 is held, the game gets nothing else from the controller. L3 alone
  still toggles battle speed as usual.

Keyboard and mouse
  R / T                        Quarter turn left / right
  F                            Reset Camera (works at any time)
  Hold Tab, move the mouse     Left/right: turn freely; up/down: raise or
                               lower the camera. The view stays where you stop
  Hold Tab, mouse wheel        Zoom

  While Tab is held, the game gets no keys, clicks or mouse movement.

The game's own camera controls (right stick, J/L, I/K, the Camera entry in
the battle menu) work as before. Its overhead views look as the game draws
them; back in the normal view, your raised camera comes back.


SETTINGS AND SPEEDS
-------------------

tor-free-camera.ini, in the game folder, appears the first time the game
starts with the mod. It holds every binding, the turning and raising speeds,
a switch for the flick's quarter turn and options to reverse each direction.
Every entry is explained inside the file. Open it with any text editor
(Notepad on Windows, Kate on a Steam Deck).

Changing the speed: four lines under [camera]. A bigger number is faster.
The stick speeds are for the stick pushed all the way; pushed part way, it
goes slower.

  stick_turn_speed = 120   Turning with the stick, in degrees a second.
                           120 turns a quarter turn in 0.75 seconds.
                           From 1 to 1000.
  mouse_turn_speed = 0.25  Turning with the mouse (Tab held), in degrees
                           for each pixel the mouse moves. 0.25 turns a
                           quarter turn in 360 pixels. From 0.01 to 10.
  stick_tilt_speed = 30    Raising and lowering with the stick, in degrees
                           a second. The camera goes from 30 to 45 degrees,
                           so 30 crosses that in half a second.
                           From 1 to 1000.
  mouse_tilt_speed = 0.1   Raising and lowering with the mouse, in degrees
                           for each pixel. 0.1 crosses the 15 degrees in
                           150 pixels. From 0.01 to 10.

Write decimals with a dot: 0.5, not 0,5. Save the file, and the change takes
effect within a second, even while the game runs. If an entry is wrong, the
mod keeps its default for that entry, and tor-free-camera.log says which
line and why. To get every default back, delete the file: the mod writes a
new one the next time the game starts.

Pick keyboard keys the game doesn't use: keys the mod doesn't take still
reach the game.

Editing it on a Steam Deck

  1. Press the Steam button > Power > Switch to Desktop.
  2. Open the game folder: in Steam, right-click Tactics Ogre: Reborn >
     Manage > Browse local files.
  3. Right-click tor-free-camera.ini > Open With > Kate.
  4. Change the numbers (Steam + X opens the on-screen keyboard), then save
     with Ctrl+S.
  5. Double-click "Return to Gaming Mode" on the desktop. The game uses the
     new numbers from its next start.

  If you start the game from Steam in Desktop Mode instead, each save of the
  file takes effect within a second, so you can try numbers while you play.


PLAYSTATION CONTROLLERS
-----------------------

Keep Steam Input on for the game (it's Steam's default): in Steam,
right-click the game > Properties > Controller, and choose "Enable Steam
Input". With Steam Input off, the game may read a PlayStation controller in
a way the mod doesn't see, and then Camera Mode does nothing. Xbox
controllers work either way, and the Steam Deck's own controls always go
through Steam Input.


KNOWN LIMITS
------------

- Sides of the map the game never shows (behind walls, the backs of castle
  structures) are filled in by the mod. Terrain is done; some walls and
  structures may still look plain or patchy from behind. Maps are being
  finished by hand: the files in tor-free-camera-edits say which of the
  game's own tiles each new side shows (one file per map, no game images).
  Its story-rooms.txt names the rooms of the story scenes, which the game
  draws as a painted picture: the mod leaves those as the game draws them.
  Without the folder the mod fills every side by its own rules.
- Units and objects are drawn for four directions only. Between quarter
  turns each shows the nearest of its four sides, as in the game's own
  overhead view.
- PlayStation controllers with Steam Input off may not get Camera Mode (see
  PLAYSTATION CONTROLLERS).
- A game update can change the code the mod looks for. The mod then turns
  off what it can't find instead of crashing, and the Version Notice says so
  (see IS IT LOADED?).


TROUBLE?
--------

Look in tor-free-camera.log in the game folder. It's plain text, written
anew each time the game starts. Among its first lines, one starting
"parts:" says "all 13 started", or names the parts that are off. When you
report a problem, please attach the log, and say which map and which angle.


LICENCE
-------

MIT; see LICENSE.txt. The zip holds only the mod's own files, no code or data
from the game. Not affiliated with or endorsed by Square Enix. Tactics Ogre is
a trademark of Square Enix.
