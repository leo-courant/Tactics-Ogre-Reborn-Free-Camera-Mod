# 39: The editor and the offline renders draw the painted story rooms with the wrong texture

**What to build:** To be decided by the user. Either the 39 painted story-room files are left alone (the mod never turns the view there), or the editor and `tools/hstest/render.c` show them as the game does, with their painted picture.

Found in ticket 33's review round 2 (2026-12-06), from the user's remark on `bg214_01`: "the gallows look messed up even in the before screenshot."

**Blocked by:** none

**Status:** wontfix (2026-12-06, the user: option 1, leave the story rooms alone; reopen if the view is ever turned in story scenes)

## What was found

- 39 map files hold a painted picture of the whole scene (`_p00`, in section D after the mesh): the 38 `bg2xx` files and `bg009_03`. The game draws that picture; the atlas the mesh's UVs point into is a leftover there. Details: `docs/battle-maps.md`, "Painted story rooms".
- The editor, its map cards and every offline render draw the mesh with the atlas. On these files that is not what the game shows: `bg206_01` is a checkerboard, `bg214_01`'s guillotine a slab of tower wall.
- They are all in `tools/editor/not-battles.txt` already, so the editor's list hides them unless "show all" is on.
- The mod builds Hidden Sides for them like for any map, but turns only the Battle camera and the action camera (slots 0 and 3); story scenes use slot 1 (ticket 07). So in the game these rooms are only ever seen in the Default View.
- `mod/edits/` has files for 9 of them (`bg009_03`, `bg200_01`, `bg203_02`, `bg210_01` to `_03`, `bg214_01`, `bg216_01`, `bg217_01`): 11 painted tiles in all, 6 done marks, 1 holes mark. They were painted against the atlas view. Nothing was changed there.

## Choices for the user

1. **Leave them.** Nothing to build. Possibly drop "show all" for these files, or say on their card that the picture shown is not the game's.
2. **Show the picture in the editor and the renders.** `analysis/ticket33/render_pic.c` does it for `bg214_01` by laying the picture over the map's own faces as the Default View sees them (scale 64·√2 pixels per unit; the picture's offset was fitted by hand for that one file). New faces have nothing to show from the picture: they would keep the atlas, or need another rule.
3. **Turn the view in story scenes too.** A larger change (camera slot 1), and then how the game lays the picture on the mesh has to be found first, in the game.

## Comments

## Comments

- 2026-12-06, the user: "yes if it is a story room, which i wouldnt know, then no need to render the map in all directions and we ensure that it is properly rendered when it is time".
