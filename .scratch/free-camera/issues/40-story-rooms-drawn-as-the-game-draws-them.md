# 40: Story rooms are drawn as the game draws them

**What to build:** On the 39 painted story rooms (ticket 39: the 38 `bg2xx` files and `bg009_03`), the mod changes nothing in the picture: none of the user's painted tiles and no Hidden Sides. The game draws them as it does without the mod.

Asked by the user, 2026-12-06: "for story maps, have them rendreed normally in game, not my versions".

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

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

- [x] On a story room, the mod's log shows no Hidden Sides built and no painted tiles applied
- [x] A story scene looks the same with and without the mod (one seen in the game, or said plainly if none could be reached from test save 001)
- [x] Battle maps are unchanged: the generator's output for them is byte for byte the same, and `tools/editor/meshes.py check` passes
- [x] `git status` shows no change under `mod/edits/` from this ticket

## Result

### How story rooms are found: from the map file's picture

- **A map file that carries a painted picture (`_p00`) is a story room, and so is every mesh of its map.** `BgMap.pictures` (`tools/mapfile/bgmap.py`) lists the `btx` textures in section D named `bgNNN_XX_pNN-<hash>`. Exactly the 39 files ticket 33 found have one: the 38 `bg2xx` files and `bg009_03`. They make 24 meshes.
- **Why the picture and not `not-battles.txt`:** the picture is the reason these rooms can't take Hidden Sides (the game draws it over a stand-in mesh), and it comes from the game's own files, so a room nobody listed is still found. `not-battles.txt` is kept by hand, and it also names 21 maps that are no story room (the 20 marked unused and `bg000_09`), which this ticket leaves alone.
- **Safety check:** `meshes.py check` refuses a map where some files carry a picture and others don't (a battle map would lose its Hidden Sides). None does today: no story-room mesh is shared with a battle map file. The only map of several meshes among them is `bg213` (two meshes, all files with pictures).

### What the install does

- `meshes.py export` (run by `make install` and `tools/package.sh`) leaves out the edits files of story rooms and writes one more file, `story-rooms.txt`: a `story room` mark, then one `mesh` line per story-room mesh, with its map files in a comment.
- Left out, on today's `mod/edits/`: `bg009_03`, `bg200_01`, `bg203_02`, `bg210_01`, `bg210_02`, `bg210_03`, `bg214_01`, `bg216_01`, `bg217_01` (all `_c0_t00.txt`). They stay in `mod/edits/` as they are.
- The mod (`mod/src/hidden_sides_hook.c`), when a mesh is first drawn, reads the folder as before. If a file with the `story room` mark names the mesh, it builds no Hidden Sides and applies no painted tiles, whatever other file names that mesh, in every `hs.py` mode. The log says, once per mesh: `hidden sides: mesh ... (N vertices, key N SUM): a story room (story-rooms.txt): drawn as the game draws it, no Hidden Sides built, no painted tiles applied`.
- `hs_parse_edits` reads the new `story room` line; `tools/hstest` ignores it (it passes no place for the mark), so the offline generator is unchanged.
- The user does nothing per map: a new story room is found from its file at the next install.

### Checks

- **Battle maps unchanged (offline).** Before (HEAD's code) and after, on a copy of `mod/edits/` taken at the start: the export writes the same 125 battle maps' files byte for byte; the 9 story rooms' files are gone and `story-rooms.txt` is new. The generator (`hstest`, built from each version) run on every one of the 284 battle meshes with its exported file gives the same new vertices (SHA-1 per mesh) and the same stats line: `analysis/ticket40/before/battle.txt` and `after/battle.txt` are identical (SHA-1 `1e5693486fbfbab2a257e449f70466db98558200`).
- **`meshes.py check` passes** (exit 0, `analysis/ticket40/check.txt`): "story rooms (ticket 40): 24 meshes, 39 map files; their edits files are kept but left out of the export: ..." and no problem.
- **In the game, the mod's log on a story room** (2026-12-06, installed as `make install` does: this ticket's DLL and the export). Reached from a New Game, not saved (as tickets 05, 13 and 16 did; no save was loaded or written, see below): the opening scene in Golyat's ruined house, `bg206_01`. Log `analysis/ticket40/t40-mod-run1.log`:
  `13:29:53.236 hidden sides: mesh 0000000025136350 (2100 vertices, key 2100 6010d14f): a story room (story-rooms.txt): drawn as the game draws it, no Hidden Sides built, no painted tiles applied`.
  It is the only `hidden sides: mesh` line of the scene; ticket 16's run of the same scene logged `(2100 vertices, flags 1): 1383 new vertices, 192 pieces ...` there.
- **In the game, with and without the mod: the same.** The same scene and line ("It's as we heard, Denam. Lanselot's returned."), full size, first with the mod (`analysis/harness/t40-mod-a.png`, `-b`, `-c`), then stock, with no DLL in the game folder and so no mod log (`t40-stock-a.png`, `-b`, `-c`).
  - The candle flickers, so no two frames are identical, even stock against stock. `analysis/ticket40/compare.py` counts pixels differing by more than 24 levels in the room under the dialogue box: stock against stock 432 to 698, mod against mod 327 to 501, mod against stock 259 to 722. The closest pair of all is mod against stock (`t40-mod-a` and `t40-stock-a`: 259).
  - Where they differ: rings around the candle and the candle's light shafts, the same pattern as stock against stock, and no straight edge of an added face: `analysis/ticket40/diff-stock-b-stock-c.png` and `diff-mod-a-stock-c.png`; side by side in `analysis/ticket40/t40-sheet.png`.
  - **How the scene was reached:** a New Game, never saved, like tickets 05, 13 and 16. No story room comes up from test save 001: every earlier mod log of a session from it lists only Almorica's mesh (9810 vertices), and the next story scenes need that Battle won. No save was loaded or written: the save folder's SHA-1s were the same before, between and after the two runs (`analysis/ticket40/saves-before.txt`).
- **`mod/edits/` untouched:** identical to the copy taken at the start (`diff -r`). `git status` shows only the user's own two uncommitted files there (`bg000_0B_c2_t00.txt`, `bg214_01_c0_t00.txt`), as before this ticket; neither is in the commit.
- **Release zip:** `tools/package.sh` passes; the zip carries `tor-free-camera-edits/story-rooms.txt` (Windows line endings), the 125 battle maps' files, and none of the 9 story rooms'.
- **The parser:** on `story-rooms.txt` (also with Windows line endings), `hs_parse_edits` matches the story meshes (`bg214_01`, `bg206_01`, `bg213_03`) with the mark set and no edit, and matches no battle mesh (Almorica `9810 cc27940e`, `bg020_0C`). `analysis/ticket40/parse_test.c`.

### For the user to look at

- Preview page (private artifact): https://claude.ai/artifact/WwDZDUGp5Lh2cwez6QzCGr: the ruined house with and without the mod, the log line, where the pixels differ.
- In the game: New Game, through the tarot cards and the opening credits (about 4 minutes); the first scene, Vyce, Denam and Catiua in Golyat's ruined house, is a story room. `tor-free-camera.log` then has the `a story room (story-rooms.txt)` line.

### Notes

- The editor still lists the story rooms under "show all" and draws them with the atlas (ticket 39). Painting them now changes nothing in the game; the check names their files as left out.
- Without the `tor-free-camera-edits` folder (a player who copies only the DLL) the mod has no list and builds Hidden Sides on story rooms as before. The release README says the folder carries `story-rooms.txt`.
- `/tmp` (a 3.1 GB tmpfs) was full during this work, mostly other sessions' scratch folders. Work files went to `analysis/ticket40/` instead.

## Comments

- 2026-12-06, the user: "40 is good, i see no difference." Accepted.
