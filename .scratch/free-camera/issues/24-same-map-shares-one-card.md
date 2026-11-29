# 24: The same map shares one card and one edits file

**What to build:** Map files that hold the same geometry, apart from float noise and vertex order, share one card in the editor and one edits file. The user paints them once, and the mod applies those edits to both.

Found on 2026-11-28 when the user asked whether the editor lists any map twice. It does.

**Blocked by:** none (ticket 23 may make it smaller)

**Status:** done (2026-11-29): the user reviewed the preview and approved it

## What was found

- **4 pairs of map files are one map on two cards.** Their triangles match to 0.001, but the floats differ in the last bits (for example y 0.408248305 against 0.408248276, or 0 against 4.9·10⁻⁸), and some vertices are in another order. So `hs_mesh_sum` gives them different keys:
  - `bg000_09_c1_t00` (with its variant) / `bg300_56_c0_t00` (with its variant)
  - `bg000_0C_c2_t00` (3 files) / `bg301_0C_c0_t10`
  - `bg009_99_c0_t00` (2 files) / `bg019_99_c0_t00`
  - `bg016_99_c0_t00` / `bg017_99_c0_t00`
- **About 11 more pairs are near-duplicates.** Each is the same battlefield with a few cells changed, so these really are different meshes. They are listed here because they look like repeats in the browser:

  | Pair | Cells with a different height |
  |---|---|
  | `bg000_09` / `bg000_56` | 5 (12 triangles) |
  | `bg000_05` / `bg000_52_c0` | 6 |
  | `bg000_06` / `bg000_53` | 11 |
  | `bg000_08` / `bg000_54` | 15 |
  | `bg000_01` / `bg000_55` | 30 |
  | `bg000_50` / `bg300_50_t00` | 38 |
  | `bg000_51` / `bg300_51` | 40 |
  | `bg000_54` / `bg300_54_t20` | 60 |
  | `bg000_52_c0` / `bg000_52_c1` | 68 |
  | `bg300_53_t00` / `_t20` | 65 |
  | `bg300_50_t00` / `_t20` | 72 |

- Slice 4 of ticket 19 checked that no key is shared by different meshes. It didn't check the reverse: one mesh under two keys.

## Options (the user decides)

- **A. One edits file names several meshes.** `hs_parse_edits` accepts more than one `mesh` line, and the editor groups the pairs onto one card. Existing files keep working. The grouping can come from a geometry match rounded to 0.001 (found automatically), or from a hand list if the near-duplicates are to share too. On a near-duplicate, tiles that don't exist show up as missed, and `meshes.py check` already reports those.
- **B. A key that ignores float noise and vertex order.** For example, hash the positions rounded and sorted. The mod and the editor both change, and so does every `mesh` line. `mod/edits/` is empty today (2026-11-28), so nothing would need migrating yet. Near-duplicates stay separate.
- In both options, check with `tools/hstest` that one edits file gives the same applied and missed counts on both maps of each exact pair.

## Decision (2026-11-29)

The user asked not to paint the same map twice: "if I decide to paint a certain map ... find the equivalent in night mode for the daytime, and have it apply across". So **option A, and the near-duplicates share too**. Option B couldn't join them.

- **The list:** `tools/editor/same-maps.txt`, by hand. It was made from `meshes.py similar` (the share of triangles two same-size meshes have in common, rounded to 0.01) and checked on the Default View pictures. 13 maps, 33 meshes: 308 meshes make 288 cards.
  - Every pair at 0.90 or more was one map, and these at 0.84 to 0.87 were too: `bg000_01`/`bg000_55`, `bg021_03`/`bg021_04` (day/night), `bg021_05`/`bg021_06` (night/day).
  - The flat `_99` cutscene strips at 0.80 to 0.90 are different stages and are left out.
- **The file:** one `mesh` line per mesh. `hs_parse_edits` now takes the loaded mesh's key and says whether any line names it; the hook and `tools/hstest` use that.
- **Old files, and maps painted apart (revised 2026-11-29).** The first build asked the user to re-save each older file so it would gain the other mesh lines. The user refused: "imagine when it will be 60 instead of 6". Now nothing is re-saved and `mod/edits/` is never rewritten for the list.
  - A file belongs to the map of its first mesh line, and `same-maps.txt` says which meshes the map has.
  - `meshes.py export DIR` writes the game's copies (`make install`, `tools/package.sh`): one per map, with a mesh line per mesh of the map. A change to the list reaches every map at the next install.
  - A map with several files is merged by the export. On 2026-11-29 the user had marked `bg017_99` and `bg019_99` done apart from `bg016_99` and `bg009_99`. The main file wins a tile painted in both, done is kept if any file has it, and holes notes are joined.
  - The editor shows such a map merged and saves into the main file only. `meshes.py check` notes these maps instead of failing.
- **Carried over** (painted file on its other meshes, through `hstest`): `bg000_05` 596/596 on `bg000_52_c0`, 577/596 on `bg000_52_c1`; `bg000_01` 278/289 on `bg000_55`; `bg021_03` 167/242 on `bg021_04`. A tile that a mesh doesn't have is skipped there. One whose source tile is missing keeps the generator's texture.

## Acceptance

- [x] The 4 exact pairs each show on one card, painted once (ticket 23 hides none of them yet)
- [x] The mod applies that one edits file to every mesh it names; `meshes.py check` covers it
- [x] The user's decision on the near-duplicates is recorded here
- [x] Without edits, the generator's output is unchanged byte for byte (only the parser changed)
- [x] The user has reviewed the preview and the list in `same-maps.txt` (2026-11-29)
