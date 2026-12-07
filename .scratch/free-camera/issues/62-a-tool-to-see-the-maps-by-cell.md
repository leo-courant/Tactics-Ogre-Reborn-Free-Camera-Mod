# 62: A tool for agents to see the maps cell by cell

**What to build:** One command that, for any map and Quarter Angle, makes the pictures an agent and the user need to point at the same spot and judge a shape:

- **Coordinates:** a turned render with each top's cell `x,z` written on it.
- **Row cuts:** a side view of any row, cell by cell, showing each column's top and foot (the game's own sides against the mod's).
- **Depth map:** a top-down map of how far each column hangs under its top, with each cell labelled.
- **Two-colour sky:** sky past or under the island in blue, which is fine; sky through something that should be solid in red; faces with nothing behind them tinted.
- **Side-by-side pages:** variants next to each other per angle, with the game's 0° once as the reference. Plain styling, saying at the top what is tested.

Every later preview page uses it.

Asked by the user on 2026-12-07, in ticket 58's interview: "It would also be beneficial if we could give you a way to better perceive the maps and their coordinates." Agreed by the user the same day.

**Blocked by:** none

**Status:** done (2026-12-07): checked by the dispatcher (a fresh run on `bg111_07` at 135°, labels on the right tops); a tool for agents, so no review by the user

## Starting points

- Ticket 58 made a first version of each picture for three maps: `analysis/ticket58/vis/tools/` (`render`, `gridlabels`, `xsec`, `chk`, `compose`, `closeup`), shown on https://claude.ai/artifact/4gwDuBeRRAfY4A4bhcrj5e, sections 2 to 5.
- How the labels work there: the renderer records which cell each pixel's top belongs to and puts the label at the centre of the visible top. Nothing is set per map.
- Offline only. Nothing goes into the mod or the editor: this tool is for checking and pointing, not for players.

## Acceptance

- [x] One command, any map file, any of 90°/180°/270° (and 0° as the reference), with the current generator or a copy of it.
- [x] Each of the four kinds of picture above, and a page that puts them side by side.
- [x] Works on ground and floating maps; nothing set per map.
- [x] Moved into `tools/` (not `analysis/`), with a short README, so later tickets use it.

## Findings

- **The tool:** `tools/mapview/` (`mapview.sh`, `mapview.py`, `check.c`, `README.md`). Run `tools/mapview/mapview.sh MAP... [--angles 45,90,...] [--var NAME=GENDIR[:EDITS]]... [--row z=N] [--out DIR] [--say TEXT]`. A map is a `Data/bg` file or its name. A variant is any folder holding `hidden_sides.c/.h`: `mod/src` or a ticket's copy. Its sources are copied and built in the work folder, so the folder is only read. The user's edits are read from `mod/edits`, never written. It makes the four pictures and a plain side-by-side page, with the game's 0° once per map. Two maps with two variants at four angles take about a minute.
- **Any yaw (ADR 0007):** `--angles` takes any whole degrees. The default is the four diagonals and the three turned Quarter Angles. At a diagonal, one row runs straight away from the camera, so its row cut is drawn as from 1° short of that angle, and its title says so.
- **Nothing set per map:** each cell's top is read off the game's mesh. Its foot is read off the drawn sides and undersides, or, on a floating map, off the generator's base table, since a block's inner cells have no face to read. Whether a map floats is the generator's own answer. The sky's solids come from the same numbers.
- **Labels are checked:** `analysis/ticket62/verify_labels.py` checks every label on the demo, 6,352 of them, in two ways:
  - **Geometry:** the label's pixel falls inside its cell's top (from the mesh), projected with the renderer's camera.
  - **The renderer's own hit:** the renderer is re-run on each label's pixel, and the face it shows there looks up and lies over that cell.
  - **Result:** 0 fails either way. As a control, the same labels moved one cell over fail (4,490 of 4,598 and all 4,598).
  - **One fix it led to:** the first version (ticket 58's) put a label at the centre of the visible top, which fell on another face for 31 partly hidden tops. A label now goes on the visible top's most interior pixel.
- **Demo:** `analysis/ticket62/page/index.html`, `bg111_05` (floating) and `bg001_01` (ground) at 45°, 90°, 180° and 270°. It compares today's generator with a snapshot of ticket 59's work-in-progress copy.
- **Not done:**
  - The tilt of ADR 0007 (ticket 65): the renderer keeps the Default View's 30°.
  - Map Objects are not drawn.

## Comments
