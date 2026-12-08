# Turning the camera is all or nothing after a game update

The mod finds the game's code by byte patterns, so a game update can leave some of its parts unable to start. If any part a turned view needs is off (the turn itself, Camera Mode, Hidden Sides, unit facing and placement, Camera-relative Input), Camera Mode stays off and the view is never turned: the game plays as stock, and the Version Notice says that parts are off. Parts that only add to a turned view (the fade, effects behind walls, Map Objects' facing) can be off one at a time. Decided by the user on 2026-12-08 (release grilling, Q5).

## Why

A turned view with one needed part missing looks like a broken mod: open backs of walls, units facing the wrong way, a cursor that goes the wrong way on screen. A player can't tell that from a bug. Stock play with a clear notice is better than a half-working camera. The extras can be missing without anything looking wrong, so turning them off alone keeps the most of the mod working.

## Considered options

- **Every part on or off by itself (what the mod did before):** keeps the most running, but lets a player turn into a broken view.
- **The whole mod off when any part is off:** also drops extras that would have worked, for no gain.
- **Refuse to start on an exe whose hash isn't known (as TO:R Editor and some patchers for this game do):** rejected (release grilling, Q22). The byte patterns already tell whether the code is still there, and this ADR makes a miss safe and visible. A hash lock would turn off a mod that still works on a rebuilt but unchanged exe. The readme and the mod page name the Tested Game Build instead.
