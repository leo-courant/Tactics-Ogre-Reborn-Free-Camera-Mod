# 02: In-game camera survey

**What to build:** Settle the camera facts that the design parked until the game could be watched, using the harness from 01. Record, with screenshots, what each Preset View looks like and how the game's "Camera: Rotate Left/Right" controls and middle-click step between them; whether the game ever switches views by itself (picking a square or target, a unit behind a tall wall), with Assist Features › Auto-Center Selection both On and Off; when the game snaps back to the Default View; how zoom behaves (steps or smooth); and what L2, L3 and the right stick do in a Battle. Also list which keyboard keys the game leaves free in a Battle.

**Blocked by:** 01

**Status:** done (2026-11-27); the Camera Mode controls were then decided with the user (see ticket 08)

- [x] Every Preset View is captured and described: angle, tilt, whether height is flattened (it looks flat; whether the geometry is really flattened is left to 04)
- [x] Automatic view switches are confirmed or ruled out, with Auto-Center Selection On and Off (a unit hidden behind a tall wall couldn't be set up on this map)
- [x] The snap-back behaviour is described: what triggers it and what view it returns to
- [x] Whether the game uses L2 and L3 in a Battle is answered (it uses both, and no pad button is free, so the defaults still need the user's call)
- [x] Free keyboard keys in a Battle are listed
- [x] Findings are written in a findings note and `GLOSSARY.md` is corrected where the game contradicts it

## Result

Findings are in `docs/camera-survey.md`. `GLOSSARY.md` was corrected (Default View, Preset View, Bird's-eye View, Yaw) and gained **Snap-back**.

- **Preset Views.** There are three, plus three zoom steps for each, so 9 camera states; the battle menu's Camera entry shows them as a 3×3 picker.
  - The Default View sits in the middle. A Bird's-eye View on each side looks straight down, turned 45° from the Default View; the two are 90° apart.
  - The right stick, J/L and the picker step between views without wrapping. The mouse doesn't change the view.
- **Steps are animated.** Yaw and tilt pass through in-between values for about 0.3 s, so the game's camera can show any yaw. That points toward the game-camera route in 04.
- **Zoom** has three steps, one per press of the right stick up/down or I/K, and isn't smooth.
- **Snap-back.** Actions, skills and dialogue show the Default View. When a player unit's turn starts, the player's last Preset View comes back.
- **Automatic switch.** This only happens with Auto-Center Selection On, and only from the Default View: picking a destination or target switches to the right Bird's-eye View, and leaving that step goes back to Default. With the option Off, Snap-back is the only view change the game makes by itself.
- **D-pad.** It is already screen-aligned in both Bird's-eye Views (up = screen up); in the Default View, up goes up-right. The keyboard cursor keys are WASD and the numpad; the arrow keys scroll the screen.
- **L2 and L3.** LT is the Chariot Tarot in a Battle (not unlocked yet at the test save) and L3 toggles battle speed. Every other pad button is bound too, so the "another free button" fallback has nothing to use. Decision needed for 08.
- **Free keys.** Many keyboard keys are free in a Battle (list in the note), for example R, F, G, T, V, B, H, the digit keys, F3 and F5–F12.
- **Harness.** It gained `tor.sh rec` (screen clips from gamescope's PipeWire stream) and `tor.sh xdo` (mouse and any xdotool command), both documented in `docs/testing.md`.
- **Options file.** Auto-Center Selection was turned On for the test, then set back to Off. No save file was written.
