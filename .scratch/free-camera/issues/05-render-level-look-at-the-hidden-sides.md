# 05: Render-level look at the hidden sides

**What to build:** A throwaway experiment to learn early whether the maps hold up when seen from other sides. Rotate the view in the Direct3D 11 shader constants on 3 to 4 different maps at about 45°, 90° and 180° of Yaw, and capture what the player would see. This is not the shipped approach; it only answers whether the back sides of maps are modelled and textured, and whether unit sprites and the wall see-through effect survive.

**Blocked by:** 03

**Status:** done (2026-11-27), pending the user's call on the verdict

- [~] Screenshots of 3 to 4 maps at about 45°, 90° and 180° Yaw: 2 Battle maps at 8 angles each, plus one story-scene map, which the battle camera doesn't drive. A third Battle map needs Almorica won first.
- [x] A verdict on whether the hidden sides of terrain and buildings are modelled and textured
- [x] Notes on how unit sprites and the wall see-through effect behave at those angles
- [x] A clear go, caution or no-go on visual feasibility, shared with the user before 06 starts: **caution**, sent as an HTML review page
- [x] The experiment code is kept out of the shipped mod: `tools/memscan/turn.py`, an analysis tool

## Result

Full write-up: `docs/hidden-sides.md`. Review page: `analysis/t05-preview/index.html` (gitignored), published as a private artifact.

- **Method changed.** The camera object from ticket 04 was turned about its target with `tools/memscan/turn.py`, not in the shader constants. That's the route ADR 0002 chose, so sprites and the cursor turn the way they will in the mod.
- **Maps.** The Golyat prologue Battle (from a New Game, not saved) and the gates of Almorica (test save 001), each at 0° to 315° in 45° steps, with a full-turn clip of each.
- **Verdict: caution.**
  - 0° to 90° and 315° are clean on both maps, apart from a few untextured risers at 90°.
  - From about 135° to 225°, faces the stock camera never sees are often missing. Golyat stays readable.
  - At Almorica, 180° to 270° is broken: the castle walls are façades and only their tops draw.
- **Sprites** stay upright and visible at all angles. Facing frames weren't checked (ticket 06 does).
- **See-through:** the exe has silhouette and occlusion shaders, but no outline showed in any capture. A unit behind a crate at 180° was just hidden.
- **Story scenes** don't use the battle camera object. Turning it changed nothing in dialogue scenes (note for 07).
- **Saves:** none written. All three save files were byte-identical afterwards, and the game folder stayed stock.

## For later tickets

- **The user:** pick one of three options:
  - test back-face culling (a Direct3D 11 experiment);
  - limit the Yaw Offset to −45° to +90°;
  - accept a cutaway from behind.

  The choice affects Quarter Turns (08) and the glossary's Quarter Angle.
- **06:** "all the way around" will look broken past 135° on maps like Almorica. That's expected, not a hook bug. Check unit facing frames and the occlusion outline there.
- **07:** story scenes build their view elsewhere. `0x411520` is the unexamined look-at to check first.
