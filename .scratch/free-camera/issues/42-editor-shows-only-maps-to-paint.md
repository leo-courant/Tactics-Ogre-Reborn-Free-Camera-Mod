# 42: The editor shows only the maps there are to paint, and counts each once

**What to build:** The editor's list and its progress count hold only the maps the user actually has to paint: no story rooms, and a map that repeats another counted once.

Asked by the user, 2026-12-06: "remove the story maps from the editor in that case - we only want to see what to edit and the progress on maps we actually need to edit. in the total number (100/200) dont count repeat maps since we dont repeat paint them anyways".

**Blocked by:** none

**Status:** done (2026-12-07), accepted (the user left the decision to the dispatcher)

## Why

- The mod draws the 39 story-room files as the game does and ignores paint there (ticket 40). Listing them in the editor, even under **show all**, invites work that changes nothing, and they are drawn with the wrong texture there (ticket 39).
- Maps that are the same mesh are painted once: variants of a map share one edits file, and `tools/editor/same-maps.txt` joins maps that repeat another. Counting each of them makes the total larger than the work there is.

## What changes

- **Story rooms are gone from the editor**: not in the list, not under **show all**, not in the counts. They are recognised the way ticket 40 does (the map file carries a painted picture), not by a hand-kept list.
  - `mod/edits/` is not touched: the user's 9 files for story rooms stay as they are. Never delete, overwrite or rewrite anything there.
- **The progress count** (done / total) counts a thing to paint once: one per mesh after `same-maps.txt` and the variants are joined, over the maps the list shows by default (battle maps). A map is done when its shared edits file is marked done.
  - The agent first writes in this ticket what the count is today and what it counts, then what it becomes (the two numbers before and after).
  - The other maps hidden by `not-battles.txt` (unused, cutscene stages) stay as ticket 23 left them: under **show all**, and not in the count.
- `tools/editor/README.md` says what the list and the count hold.

## Acceptance

- [x] No story room appears in the editor, with or without **show all**
- [x] The count's total equals the number of distinct meshes among the listed battle maps, and its done number the distinct meshes marked done; both numbers are written in the ticket with how they were checked
- [x] Maps that share a mesh still open and paint as before, and saving one still marks them all (opening, the generator and saving the done mark tested; brush painting not clicked, its code is unchanged)
- [x] `tools/editor/meshes.py check` passes and `git status` shows no change under `mod/edits/` from this ticket
- [x] A preview page with screenshots of the list and the count, before and after
- [x] The share of battle maps done shows as a percentage, in bold, at the end of the list's count line, over the same maps the count holds, and follows a saved done mark (added by the user, 2026-12-06)

## Result

### The count before and after

Measured on a copy of `mod/edits/` taken at 16:29 (`analysis/ticket42/edits`), through the editor's own page in a headless Chromium (`analysis/ticket42/before-count.txt`, `after-count.txt`):

- **Before, show all off:** `243 shown. 243 battle maps (44 others hidden): 93 done, 77 with painted tiles, 6 with holes.` It counted cards. A card is one map: its variants (one mesh, several files) and the other meshes `same-maps.txt` joins to it, all painted in one edits file. So repeats were already counted once there.
- **Before, show all on:** `287 shown. 287 maps (44 not battles) in 394 map files: 118 done, 82 with painted tiles, 7 with holes.` That count took in the 21 unused or cutscene maps and the 23 story-room cards.
- **After, show all off:** `243 shown. 243 battle maps (21 others hidden): 93 done, 77 with painted tiles, 6 with holes. **38% done**`. The total and done stay at 243 and 93. Only "others hidden" moves, from 44 to 21: the 23 story-room cards are gone.
- **After, show all on:** `264 shown. 243 battle maps (21 others shown, not counted): 93 done, 77 with painted tiles, 6 with holes. **38% done**`. The count is the battle maps only.
- **Why the total doesn't drop:** the 243 battle maps are 258 meshes in 355 map files. Variants and `same-maps.txt` already join them into 243 cards, one edits file each. `meshes.py similar` (`analysis/ticket42/similar.txt`) lists no pair of battle meshes sharing 80% or more of their triangles that isn't already joined. Its unjoined pairs are all `_99` debug strips, which are not battles.
- **Checked independently** from `meshes.py`, not through the editor (`analysis/ticket42/count-check.txt`): 287 maps, 23 story-room maps (24 meshes, 39 files), 21 other not-battles, 243 battle maps, 93 done.
- **The dispatcher's 93 of 243 (38.3%)** agrees with this. The user's editor showed 94 done and 78 painted because the user painted `bg000_0A_c2_t00` and marked it done at 16:35, after the copy was taken. On the live `mod/edits/` at 16:35 it is 94 of 243 (38.7%), so the editor shows **39% done**.

### What changed

- `tools/editor/serve.py`: `/api/maps` leaves out every map file of a story-room mesh (`meshes.story_rooms`, ticket 40's test: a file of the map carries a painted picture). So the list, show all and the map menu (394 files, now 355) never have them. The 39 files dropped are exactly the 39 with a picture. Every other file's entry is the same as before, field for field.
- `tools/editor/editor.js`: the count line keeps its form, and its numbers are over the battle maps' cards also with show all on. "others hidden" becomes "others shown, not counted" there. It ends with the share done in bold, rounded to the nearest percent and capped at 99% until every battle map is done. It is redrawn on each save, as the cards are, so a done mark counts once saved.
- `tools/editor/index.html` (show all's tooltip), `README.md` (the list and the count), `not-battles.txt` (header: story rooms are never listed, whatever the list says), `meshes.py` (docstring).
- The story rooms' lines in `not-battles.txt` stay, as the record of the game's names. `mod/edits/` is untouched: the 9 story-room files stay.
- The user must **restart their editor** to see this. The server finds the story rooms when it starts, and the page is read on load.

### Checks

- `meshes.py check` exits 0 (`analysis/ticket42/check.txt`).
- Done mark on a shared map (`analysis/ticket42/shot2.py`, `done-count.txt`): on the copy, `bg021_06_c0_t00` (the second mesh of the map `bg021_05`) opened, and the generator ran (`edits 0 applied 0`). Done was ticked and saved: one file, `bg021_05_c3_t00.txt`, was written, the card showed done, and the count went 93 to 94 (38% to 39%). Unticking and saving again removed the file, and the count went back to 93. Ticking without saving changes nothing until the save.
- `mod/edits/`: the copy equals it, but for `bg000_0A_c2_t00.txt`, which the user wrote at 16:35 in their own editor. `git status` there shows only the user's own changes (`bg000_0B_c2_t00.txt`, `bg214_01_c0_t00.txt`, and the new `bg000_0A_c2_t00.txt`). None of them is in this ticket's commit.
- Tested on my own editor on ports 8790 (before) and 8791 (after), with `--edits analysis/ticket42/edits`. No editor on port 8765 was touched.

### Pictures

- Preview page (private artifact): https://claude.ai/artifact/4EqpqwDnKJ8b1SfpC4eMw1
- Screenshots: `analysis/ticket42/before-list.png`, `before-all.png`, `before-story.png`, `after-list.png`, `after-all.png`, `after-story.png`, `done-top-start.png`, `done-top-done.png`, `done-list-done.png`, `done-top-undone.png`; the page's crops in `analysis/ticket42/preview/`. Made by `analysis/ticket42/shot.py` and `shot2.py` (headless Chromium over the DevTools pipe).

## Comments

- 2026-12-06, the user, added to this ticket: "give me a % of the ratio (done / undone not story)", then "at the top of the editor next to that other sort of info".
- 2026-12-06, the user, on where it goes: "it should show in bold "149 shown. 243 battle maps (44 others hidden): 94 done, 78 with painted tiles, 6 with holes." next to this". Built as that line with the share at its end in bold: `... 6 with holes. **39% done**`. Of the line's numbers, only "44 others hidden" moves, to 21, because the 23 story-room cards are no longer listed. 243, done, painted and holes count the same maps as before. ("149 shown" depends on the filter and menu chosen.) A first version also showed the count at the top of the left panel; it was taken out once the user said where the share goes.
- 2026-12-07, the user: "you decide for 42". The dispatcher accepted it: the agent's checks (story rooms gone from the list and the count, the count over battle maps, the bold share following a saved done mark) were verified on return, and the code is still in place after tickets 48 and 52 (`serve.py` leaves out story rooms; `editor.js` writes the bold share).
