# 40: Story rooms are drawn as the game draws them

**What to build:** On the 39 painted story rooms (ticket 39: the 38 `bg2xx` files and `bg009_03`), the mod changes nothing in the picture: none of the user's painted tiles and no Hidden Sides. The game draws them as it does without the mod.

Asked by the user, 2026-12-06: "for story maps, have them rendreed normally in game, not my versions".

**Blocked by:** none

**Status:** ready-for-agent

## Why

- These rooms are a painted picture over a stand-in mesh, and the mod never turns the view there (tickets 33 and 39). Nothing the mod adds can be seen rightly.
- The user painted 9 of them in the editor against the wrong texture (11 painted tiles, 6 done marks, 1 holes mark in `mod/edits/`), before anyone knew what they were.

## What changes

- The mod applies no painted tiles to a story room and builds no Hidden Sides for it.
- Which files are story rooms is derived, not listed by hand per map: from the file itself (it carries the painted picture, `_p00`, ticket 33's finding) or from `tools/editor/not-battles.txt` at install time. The agent picks whichever is sound and says why in the ticket.
- **`mod/edits/` is not touched.** The user's files for these rooms stay in the repo as they are: not deleted, not rewritten, not cleaned. They are only left out of what the mod uses (at install and in the release zip, or skipped by the mod when it loads the map).
- The user does nothing per map.

## Open (dispatcher's reading, to confirm with the user if it matters)

- "Story maps" is read as the 39 painted rooms only. The other maps hidden from the editor (the 20 the game marks unused) are not in this ticket.

## Acceptance

- [ ] On a story room, the mod's log shows no Hidden Sides built and no painted tiles applied
- [ ] A story scene looks the same with and without the mod (one seen in the game, or said plainly if none could be reached from test save 001)
- [ ] Battle maps are unchanged: the generator's output for them is byte for byte the same, and `tools/editor/meshes.py check` passes
- [ ] `git status` shows no change under `mod/edits/` from this ticket
