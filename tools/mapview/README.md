# mapview: see a map cell by cell

Ticket 62. One command makes the pictures that let an agent and the user point at the same cell and judge a map's shape at any turned yaw. The camera turns freely ([ADR 0007](../../docs/adr/0007-free-turning-as-in-triangle-strategy.md)), so the diagonals are covered as well as the Quarter Angles. It works offline only: nothing here goes into the mod or the editor.

## Running it

```sh
tools/mapview/mapview.sh bg111_05_c0_t00                       # today's generator, 45° to 315° in 45° steps
tools/mapview/mapview.sh bg111_05_c0_t00 bg001_01_c0_t00 \
    --angles 45,90,180,270 --var today=mod/src --var t59=analysis/ticket59/src/new \
    --out analysis/ticketNN/page --say "What this page tests"
```

`mapview.sh` runs `mapview.py` in the editor's Python, a venv with Pillow made on first use (`tools/editor/python.sh`). Like the editor, it needs Zig 0.17.1 ([docs/mod.md](../../docs/mod.md#build)), or `ZIG=/path/to/zig`. Two maps with two variants at four angles take about a minute.

## Inputs

- **Maps:** map file names (`bg111_05_c0_t00`) found in the game's `Data/bg`, or paths to `.dat` files. The game folder is found as the editor finds it; `--bg DIR` points elsewhere.
- **Variants:** `--var NAME=GENDIR[:EDITS]`, one or more. Each variant is one build of the generator:
  - `GENDIR` holds `hidden_sides.c` and `hidden_sides.h`. If it has its own `hstest.c`, that one is used; otherwise `tools/hstest/hstest.c` is.
  - The sources are copied into the work folder and built there, so `GENDIR` is only read. It can be `mod/src` or a ticket's copy.
  - `EDITS` is `auto` (the default), `none`, or the path of an edits file. `auto` means the user's painted tiles and base cuts as the game reads them: the map's files in `mod/edits/`, merged as `tools/editor/meshes.py` does. They are read and copied, never written.
  - With no `--var`, the one variant is `today=mod/src:auto`.
- **Angles:** `--angles` takes any yaws in whole degrees. The default is `45,90,135,180,225,270,315`: the diagonals and the Quarter Angles. The game's own 0° is always shown once per map, as the reference. Any yaw other than 0° shows the turned scene, as the mod draws it.
- **Rows:** `--row z=N` or `--row x=N`, as many as wanted. By default the tool picks, for each axis, the row with the most cells.
- **Page line:** `--say TEXT` is the page's first line, saying what is tested. A plain summary is written when it is left out.
- **Folders:** `--out DIR` is where the page goes (default `analysis/mapview/page`). `--work DIR` holds the builds, decoded maps and renders (default `analysis/mapview`). Both are under the gitignored `analysis/`, because decoded game data stays out of git.

Nothing is set per map. Each cell's top and foot are read off the meshes. Whether a map floats is the generator's own answer.

## Outputs

`OUT/index.html` is a plain page with relative paths. Each map has four kinds of picture. Each kind shows the game's 0° first, then one row per turned angle with the variants side by side. Each JPG is at most 1600 px wide.

- **Coordinates** (`labels-VARIANT-ANGLE.jpg`): the render with the cell grid drawn on the tops. Each visible top is labelled with its cell `x,z`. The label sits inside what shows of that top, so it stays on the top even where another face hides part of it. Tops with under 60 visible pixels get no label.
- **Row cuts** (`rowcut-zN-ANGLE.jpg`): a side elevation of one row, seen from the side that angle shows, with cells in screen order. At a diagonal (45°, 135°, ...), one of the two rows runs straight away from the camera. That row is drawn as from 1° short of that angle, and its title says so. It has one panel for the game's own sides at 0° and one per variant, showing each cell's top, its foot and the hang in steps. On the variant panels, grey marks where the game's own sides still show, and a red tick marks the game's 0° foot.
- **Depth** (`depth-VARIANT-ANGLE.jpg`): a top-down map, turned as the render is (the far side at the top). Each cell is coloured by how many steps its column hangs under its top, and labelled `x,z` and with that hang.
- **Two-colour sky** (`sky-VARIANT-ANGLE.jpg`): the render with each sky pixel coloured by its view ray. Light blue means the ray passes past, under or between the columns, which is fine. Red means it passes through a cell's solid, from the cell's top down to its foot, which should be solid. Faces with nothing closed behind them are tinted red.
- **Numbers:** `MAP/cells-VARIANT.txt` and `cells-game.txt` hold each cell's top, foot, hang, underside, side feet (the game's own and the generator's) and the base block's end, in steps. `MAP/labels-*.json` holds where each label sits in the full 1920x1080 render. `MAP/renders.json` holds the renderer's command and camera, so any pixel can be traced back with the renderer's `PIXDBG`.

### How the numbers are read

- **Top:** the highest face looking up at the cell's centre, in the game's mesh.
- **Foot:** the lowest point drawn for the cell's column. That is the lower of the side faces standing against the cell and any face looking down under it. On a floating map, each base cell's foot is where the generator ends its block (its base table, the user's base cuts applied), because a block's inner cells have no face to read it from. On a ground map, a cell with no side face has no foot (`-`).
- **Solid, for the sky:** on a floating map, each cell from its top to its foot. On a ground map, each cell from its top down to the map's bottom, unless a face looks down under it (an arch).

## Files

- `mapview.py`: the command. Its docstring repeats the options.
- `mapview.sh`: runs it in the editor's Python.
- `check.c`: the renderer, ticket 34's checker as ticket 58 extended it (orthographic, 30° down, cut-out texels see-through). `mapview.py` builds it into the work folder and uses its `CLEAN`, `CELLS`, `SOLID` and `FRAME` outputs. Its own checks still print their numbers, but nothing here reads them.
