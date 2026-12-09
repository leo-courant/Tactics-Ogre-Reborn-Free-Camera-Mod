Tactics Ogre Reborn Free Camera @VERSION@
==========================================

Turn the battle camera all the way round in Tactics Ogre: Reborn (Steam, PC).
In a Battle, you can turn the view freely or a quarter turn at a time, raise
it a little to see over walls, see behind walls and cliffs, and the cursor
keys follow the turned screen. Units stand
and face the right way at every angle, and each Battle starts from the game's
own view.

Made for the Steam version, build 15883459 (November 2026). Tested on Linux
with Proton Experimental. Windows should work the same way but hasn't been
tested yet.


INSTALL
-------

1. In Steam, right-click Tactics Ogre: Reborn > Manage > Browse local files.
   This opens the game folder, which holds "Tactics Ogre Reborn.exe".
   (Steam Deck: do this in Desktop Mode.)
2. Copy dinput8.dll and the folder tor-free-camera-edits from this zip into
   that folder. The edits folder holds the hand-painted textures for the
   sides of the maps the game never shows (see KNOWN LIMITS).
   To update, copy the new zip's files over the old ones: your settings
   file isn't in the zip, so your settings stay (see SETTINGS).
3. Start the game. The mod writes tor-free-camera.log into the game folder
   each time the game starts, and tor-free-camera.ini, your settings, if
   it isn't there yet.

Linux and Steam Deck (Proton): that's all with Proton Experimental. If no
tor-free-camera.log appears after starting the game, set this in Steam >
Properties > General > Launch Options, then start the game again:

    WINEDLLOVERRIDES="dinput8=n,b" %command%

Windows: steps 1 to 3 are all there is. (Not tested yet.)


UNINSTALL
---------

Delete these from the game folder:

    dinput8.dll
    tor-free-camera.ini
    tor-free-camera.log
    tor-free-camera-edits (the folder)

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


SETTINGS
--------

tor-free-camera.ini, in the game folder, holds every binding, the turning
and raising speeds, a switch for the flick's quarter turn and options to
reverse each direction. Every entry is explained inside the file. Changes take effect
within a second, even while the game runs. If an entry is wrong, the mod
keeps its default and tor-free-camera.log says which line and why. Delete
the file to get the defaults back.

The mod never changes a line of the file. When an update brings new
settings, it adds them at the end of your file, under "; added by" and the
version, with their defaults and explanations; the rest of the file stays as
you left it.

Pick keyboard keys the game doesn't use: keys the mod doesn't take still
reach the game.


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
- Controllers the game reads through DirectInput instead of XInput (for
  example a PlayStation controller with Steam Input turned off) don't get
  Camera Mode. Xbox controllers and controllers going through Steam Input do.
- A game update can change the code the mod looks for. Then the mod turns off
  the part it can't find (the log says which) instead of crashing.


TROUBLE?
--------

Look in tor-free-camera.log in the game folder. Its first lines say which
parts of the mod started; an "off" means that part couldn't find what it
needed in the game.


LICENCE
-------

MIT; see LICENSE.txt. The zip holds only the mod's own files, no code or data
from the game. Not affiliated with or endorsed by Square Enix. Tactics Ogre is
a trademark of Square Enix.
