# 23: The editor lists only battle maps

**What to build:** The editor's map list (`make editor`) shows only meshes that are used in a Battle, so the user doesn't paint cutscene rooms, test maps or flat stages. A "show all" option keeps the rest reachable.

Found on 2026-11-28 when the user asked whether every map in the editor is a battle map. It isn't.

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## What is listed today

- `tools/editor/meshes.py` (`MAP_RE`) takes every `bgNNN_XX_*.dat` in `Data/bg`. Only `bg_common.dat` and `back/` are left out, and nothing checks that a map is used in a Battle. The result is 394 files on 308 cards.
- Each of the 308 meshes was rendered in the Default View and looked at by eye. These are guesses from the pictures, not taken from game data:
  - **Almost certainly not battles (24 cards):**
    - `bg200` to `bg218` (23 cards): tiny rooms (5×6 to 12×10) and placeholder checkerboard rooms (`bg206`, `bg207`, `bg213`, `bg218`). Also flat sea planes (`bg210_01`, `_02`, `_03`), a blue box (`bg215_01`) and a flat green plane (`bg217_01`).
    - `bg999_02`: a flat checkerboard, probably a test map.
  - **Probably not battles (20 cards):** every `bgNNN_99_c0_t00`. Most are flat striped strips (grass, road, river), often with a black half, and look like cutscene stages. Exceptions: `bg000_99` has a church, and `bg022_99` is a ring version of `bg022_01`.
  - **Unclear:** `bg112_01` (a small structure in a big black plane) and `bg009_03` (an 8×7 dark room). [docs/battle-maps.md](../../../docs/battle-maps.md) also notes that `bg009_01` loads on the way into Almorica but isn't the battlefield.
- So about 44 to 46 of the 308 cards are probably not battle maps.

## Approach

1. **Prefer the game's own list.** Look for the table that names a Battle's map (scenario or battle data in the game folder, or the exe's map loader) and take the set of `bg` files it can load. Timebox it: if it isn't found quickly, go to step 2.
2. **Otherwise, a hand-made exclude list** in `meshes.py`, starting from the list above. Each entry gets a one-line reason, and the user confirms it from a preview of the excluded maps' pictures.
3. **Editor:** the list hides the excluded meshes by default and has a "show all" toggle beside the all / not done / done menu.
4. **Leave the mod alone.** Hidden Sides still runs on any map the game loads. Only the editor's list changes.

## Acceptance (draft)

- [ ] The editor lists only battle maps by default, and "show all" brings back the rest
- [ ] Where the list comes from (game data, or hand-made with reasons) is written in `tools/editor/README.md`
- [ ] The user has seen the excluded maps' pictures and agreed
- [ ] `meshes.py check` and `make install` behave as before

## Notes

- 2 of the 4 exact duplicates in ticket 24 (`bg009_99` / `bg019_99` and `bg016_99` / `bg017_99`) are `_99` maps. If this ticket hides them, ticket 24 shrinks to 2 pairs.
- Contact sheets of all 308 meshes were made on 2026-11-28 with `serve.Maps.thumb`. They are not kept, and are easy to remake from `analysis/editor/cache/*.thumb.png`.

## Comments

### 2026-11-29: built, waiting on the user's review

**Step 1, the game's own list: not found in the timebox.** Looked in:
- `Data/battle/battle_data_release.dat`: a `pakd` of 88 parts, mostly `xlce` tables (count, header 0x10, record size). No field of any table reads as map numbers (u16 values all among the `bg` numbers, including 1xx to 3xx), nor as map and variant (`m<<8|v`, `m*100+v`, or a byte pair).
- `Data/event` (event_data, chapter_*, 826 scene scripts), and one `battle/entry` file: no `bg` names or numbers found by the same scans.
- `Data/FileTable.bin` (plain): every file's path and size. It lists all 394 `bg` files, with no table of which one a Battle loads.
- The exe: there's no `bg%03d`-style format string. Only `021_04` and `020_39` sit beside `Bg\BgManager.cpp`, so the name is probably built from numbers in code.
- `menu`: one `map_info_bg_%04d` picture, and `mapname/STRONGHOLD_*` (world map names).
Going further means tracing BgManager's loader in the exe, which is a ticket of its own if wanted.

**Step 2, a hand-made list:** `tools/editor/not-battles.txt`, one map file a line with why: the 17 `_99` maps, the 22 `bg2xx` cards and `bg999_02` (40 of 287 maps). `bg112_01` and `bg009_03` stay listed for now (unsure).
- `meshes.py`: `not_battles()`, `hidden_maps()`. `check` refuses a name that is no map file, and counts the hidden maps. Its output is otherwise unchanged, and `export` writes identical files.
- `serve.py`: `/api/maps` gives each map `notBattle` (why, or null).
- Editor: the list hides them, **show all** brings them back, and each hidden card says why.
- Preview for the user: https://claude.ai/artifact/LvSC4oci2ERUXad6WJiwiP

Open questions for the user: `bg000_99` (100 painted tiles), `bg214_01` and `bg200_01` (holes notes), `bg022_99`, `bg112_01`, `bg009_03`.

### 2026-11-29: the game's own names decide it

The user doesn't know the game ("you check"), so the list now comes from the game's data instead of the pictures.
- **`Data/system/system_data.dat` names every map file**: each path is followed by a UTF-8 Japanese name. That is the place for a battlefield, a room for the `bg2xx` event stages, or the developers' note. Their leftovers are marked `(unused)`: every `_99` (`debugMapNN`), the `op_bg000_*` opening maps, Mt. Wyebri 10 to 16 and 21 (`bg018_1x`, `bg018_21`), and `bg999_02` (`テスト用`, for testing). Written up in [docs/battle-maps.md](../../../docs/battle-maps.md#which-file-is-which-map).
- **`Data/WarrenReport/common/btl_image_bgNNN_XX.dat`**: a picture for each of 117 story Battles. None of the hidden maps has one.
- No battle table field indexes the name table cleanly (u16 scans of every table), so a Battle's map file still isn't named anywhere I found.

**The list is now 52 of 287 cards**, each line quoting the game's name. A card is hidden only if none of its files has a battlefield's name, so `bg000_04`/`05`/`06`/`08`/`50` stay: each `op_…(unused)` mesh is one map with a named Golyat quarter (`bg300_5x`, `bg000_52_c1`).
- 28 cards marked unused, including 10 the pictures had missed: `bg000_07`, `bg000_0E`, Mt. Wyebri 10 to 16 and 21.
- 2 cutscene stages: `bg000_09` ("Demo 04-3") and `bg009_03` ("Chapter4 01").
- 22 `bg2xx` event rooms.
- Kept after checking: `bg016_50` ("cliff for the Azelstan episode", drawn as a battlefield) and `bg112_01` (San Bronsa aerial, indoors 01: a dungeon floor).

The user's painted tiles on now-hidden maps: `bg000_07` (688 tiles), `bg000_99` (100), `bg203_02` (6), `bg009_03` (5) and `bg016_99` (4). The first two are marked unused by the game, so those tiles probably never show in-game. Nothing was changed or removed.

### 2026-11-29: Mt. Wyebri kept

The user chose to keep Mt. Wyebri 10 to 16 and 21 (`bg018_10`..`16`, `bg018_21`) in the list, though the game marks them unused. `not-battles.txt` says so where they would go. The list is now 44 of 287 cards (20 unused, 2 cutscene stages, 22 event rooms), and 243 battle maps are listed.

### 2026-12-06: the user on the open questions

"For ticket 23, keep all the mount volcano maps." Dispatcher's reading: Mt. Wyebri, already kept in the list since 2026-11-29 (above), so nothing to change. The user has not yet said whether the ticket as a whole is accepted.

### 2026-12-06: accepted

The user: "Yes, ticket 23 is accepted."
