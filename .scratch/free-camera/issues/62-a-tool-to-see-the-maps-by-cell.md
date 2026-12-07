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

**Status:** ready-for-agent (2026-12-07): lower priority than 59 and 60

## Starting points

- Ticket 58 made a first version of each picture for three maps: `analysis/ticket58/vis/tools/` (`render`, `gridlabels`, `xsec`, `chk`, `compose`, `closeup`), shown on https://claude.ai/artifact/4gwDuBeRRAfY4A4bhcrj5e, sections 2 to 5.
- How the labels work there: the renderer records which cell each pixel's top belongs to and puts the label at the centre of the visible top. Nothing is set per map.
- Offline only. Nothing goes into the mod or the editor: this tool is for checking and pointing, not for players.

## Acceptance

- [ ] One command, any map file, any of 90°/180°/270° (and 0° as the reference), with the current generator or a copy of it.
- [ ] Each of the four kinds of picture above, and a page that puts them side by side.
- [ ] Works on ground and floating maps; nothing set per map.
- [ ] Moved into `tools/` (not `analysis/`), with a short README, so later tickets use it.

## Comments
