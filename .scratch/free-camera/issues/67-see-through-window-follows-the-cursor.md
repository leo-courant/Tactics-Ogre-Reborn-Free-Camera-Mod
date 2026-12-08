# 67: Walls and houses fade out of the way

**What to build:** When a wall, house, tower or other built piece hides the cursor's cell or a unit, the whole piece fades to half strength, so the player can see and target what is behind it. Plain terrain never fades; a unit it still hides is drawn through it as a faint figure. Everything follows the user's picks in ticket 69, whose section "### Ticket 67's spec" is this ticket's spec: read it whole.

Asked by the user in ticket 57's interview (Q3, Q10, Q11), changed after ticket 66's probe (Comments below), and specified one aspect at a time from samples in ticket 69 (picks 1 to 5, 2026-12-07).

**Blocked by:** 64, 66, 69 (all done).

**Status:** done (2026-12-08), accepted by the user

## The spec in short (ticket 69 has the details)

1. **What fades (H″):** each map's pieces are worked out from its shape alone, with nothing set per map. Every whole piece that hides the cursor's cell or a unit fades. Terrain never fades. Units still hidden are drawn a second time at 35% with the depth test off.
2. **How far:** 50%, one layer. Units draw whole over it, and the piece's tops fade with it.
3. **Where the fade starts:** a flat dark cap, like a cross-section.
4. **While turning:** what fades is worked out again at every angle, and each piece fades in or out over about 0.2 s.
5. **At 0°:** nothing fades, but the faint figures still show. The preview shows a 0° frame with a figure, so the user can say whether figures should go at 0° too.

Still holds from the interview: no Direct3D 11 hook (ADR 0003). It works on whatever the map draws (the game's faces and Hidden Sides), changes neither the Hidden Sides generator nor `mod/edits/`, and does not wait on ticket 58's tickets.

## Where to start

- **The fade:** ticket 66's probe draws faces at any alpha with the game's own commands, and has the depth-test flag. It is in `mod/src/blend_probe.c`, switched off, with notes in ticket 66.
- **Offline reference:** `analysis/ticket69/src/fade.c`, option J with `ALPHA=0.5 CAP=2 GHOST=0.35`, does all of it on the map files. It also finds the pieces.
- **Rays:** the hook already has ray tests against the map and Hidden Sides (`hidden_sides_ray_blocked`, the grid walk used by `glow.c`).
- **The cursor's cell and the units' cells:** these have to come from the game. The probe set its centre by hand.

## Acceptance

- [x] In the game, at rest and while turning freely, with the cursor walked behind a wall:
  - Almorica 180° and 135° (the castle wall);
  - `bg019_04` 180° (the walled yard, including a unit on the wall walk);
  - the hillside town `bg000_50` around 200° (houses fade; the front cliff stays whole; figures show);
  - one floating map;
  - one odd free angle.
  No visible frame drop.
- [x] A 0° frame on a map where the game's own view hides a unit: nothing fades, and the figure shows.
- [x] A plain preview page of in-game captures and a clip of a turn, saying at the top what is tested.
- [x] `mod/src/blend_probe.c` is replaced or folded in; nothing of the probe is left switched off for no reason.
- [x] `docs/mod.md`, `GLOSSARY.md` (terms for a faded piece and a figure), and an ADR for the approach.

## What was built

- `mod/src/fade.c`, `fade.h` (new): the Pieces per map (on the Hidden Sides build worker), the decision each frame (cursor, units, a ray grid over the faces the view draws, cached at rest), the map's group drawn in parts (the opaque rest, the caps, the faded Pieces one layer deep at their own alpha), and the Figures (the draw-list callback `0x3a25f0` hooked, each still-hidden unit drawn again). `mod/src/hidden_sides_hook.c`: a small, separate change (the probe's branch replaced by one call to `fade_group`, `fade_prepare` and `fade_free` on the slot, a `fade_draw` helper); `dllmain.c` calls `fade_install`. The probe (`blend_probe.c`, `.h`, `tools/memscan/blend_probe.py`) is deleted.
- `tools/memscan/fade.py` (new, analysis): reads the fade's numbers and sets its fields in the running game (`on=0` for before/after).
- Docs: `docs/mod.md` (a "Walls and houses fade" section, the log lines, three hook points), `GLOSSARY.md` (**Piece**, **Figure**), [ADR 0008](../../../docs/adr/0008-walls-and-houses-fade-by-pieces.md), ADR 0007's window lines point to it.
- Details decided where the spec left them open (simplest way, matching the picks):
  - A cap's colour: the Piece's own top texture under a flat dark vertex colour (`0x58` of `0x80`), so it reads as a dark cross-section in the map's own tone (the offline 56, 52, 50 was nearly black in the game).
  - "Still hidden" for a Figure: 4 points from 0.5 to 1.35 above the unit's feet, set 0.35 toward the eye, any one blocked by a face turned to the eye. Feet are left out: a unit standing behind a 1-step ledge isn't a Figure.
  - The one-layer test: a raster along the view in 0.1-unit cells, recomputed only when the view or the set of faded Pieces changes.
  - Over the frame allocator's budget (ticket 34's `over_budget`, no map of the game) nothing fades.

## Findings

- **A unit's draw sets its own depth state.** Its records (logged once as `fade: a Figure's draw records`): `18(4) 1e 1d(1.0, 1.0) 1f(2) 2d(2,1) 2d(4,0) 2d(80,1) 2d(10,1) 2d(8,1)` then the texture, matrix and draw records. Record `0x1f` is the depth compare (2 = less, 8 = always: setting it to 8 drew the whole unit over a roof that hid half of it). So clearing flag `0x01` before the unit's draw did nothing: the first build's Figures were cut by whatever hid them. The fix edits the records the second draw has just written (compare 8, no depth writes) and writes the game's compare back after. The map's group is drawn before the units in the same command stream (its allocator position is lower).
- **Pieces in the game against the offline reference:** Almorica 9 (offline 10), `bg019_04` 3 (offline 1), `bg000_50` 26 (offline 25), `bg111_10` 10. The game's mesh includes the Hidden Sides' copy and the turned view's faces, which the offline tool didn't; not chased further, the in-game result is what the pictures show.
- **The hillside town at 200° is the busiest scene.** With the cursor below the raised grass block, the whole block is one Piece and fades with the houses' fronts; its side faces nearest the eye show as see-through slabs. That is the rule as picked (H″): worth the user's look.
- **The camera's turn swings the view about its pivot, not the cursor** (ticket 37's ground pivot): with the cursor off-centre, a stick turn from 130° swept the view off the map. Not this ticket's; the clip was made after panning the castle to the middle.

## Checks (2026-12-08)

Build: this commit's source (`analysis/ticket67/dinput8-tested.dll`, the same bytes), the user's `mod/edits/` exported by `make install`. Save 001, muted. Angles set at rest with `tools/memscan/yaw.py`; turns made with the real stick (L2 held, right stick). Other maps swapped in for Almorica's two map files (`bg003_01_c0_t00.dat`, `_t20.dat`), backed up in `analysis/ticket67/bg-backup/` and put back (hashes match `analysis/ticket67/bg-before.sha256`). Saves unchanged (`analysis/ticket67/saves-before.sha256`). The game folder is as found (no DLL, no edits folder; `tor-free-camera.ini` and `.log` put back from `analysis/ticket67/found/`). Logs: `analysis/ticket67/mod-*.log`. Each pair: `analysis/harness/NAME-on.png` (fade on) and `NAME-off.png` (off).

| Scene | Cursor | Pieces fading | Faded triangles drawn / left out (one layer) | Figures | Picture |
|---|---|---|---|---|---|
| Almorica 180° | (7, 11) | 3 | 954 / 178 | 2 | `t67-final-alm180` |
| Almorica 135° | (2, 10) | 1 | 881 / 149 | 0 | `t67-final-alm135` |
| Almorica 205° (odd angle) | (7, 11) | 2 | 919 / 167 | 1 | `t67-final-alm205` |
| Almorica 160° (earlier build) | (7, 11) | 2 | | | `t67-alm160` |
| Almorica 20° (earlier build) | (7, 11) | 0 | | | `t67-alm020` |
| `bg019_04` 180°, cursor on the raised walk (ELEV 9) | (7, 6) | 1 | 1336 / 386 | 6 | `t67-b19-180walk` |
| `bg019_04` 215° | (7, 6) | 2 | 1352 / 386 | 3 | `t67-b19-215walk` |
| `bg019_04` 0° | (7, 6) | 0 | | 0 | |
| `bg000_50` 200° | (18, 15) | 8 (6 for units) | 1192 / 1530 | 9 | `t67-final-b50-200` |
| `bg000_50` 0°, Denam moved behind a house to (20, 6) | (20, 6) | 0 | | 3 | `t67-b50-000fig` (on = Figures on, off = Figures off); red tint `t67-dbg-b50-000fig-red.png`, whole figure through the roof `t67-dbg-solid1f.png` |
| `bg000_50` 1° (what fades there) | (20, 6) | 2 | 266 | 1 | `t67-dbg-b50-001.png` |
| `bg111_10` 90° (floating) | (19, 8) | 3 | 2679 / 778 | 9 | `t67-f10-90` |
| `bg111_10` 200° | (19, 8) | 2 | 2243 / 381 | 5 | `t67-f10-200` |
| `bg111_10` 270° | (19, 8) | 0 | | 2 | `t67-f10-270` |

Pieces per map (log): Almorica 9 on 71 cells (2314 triangles, 316 caps, 0.8 ms); `bg019_04` 3 on 109 (3236, 436, 0.5 ms); `bg000_50` 26 on 263 (6383, 1083, 2 ms); `bg111_10` 10 on 84 (8707, 324, 5.4 ms).

Cost: the decision takes at most 2.4 ms on a frame where the view or cursor moves (`ms_max`), about 0.005 ms at rest (cached). Frame rate from the switch's frame counter over wall time: 60.0 at rest; a stick turn 60.0 with the fade off and 59.9 with it on (57.9 to 60.0 over the recorded turns, the spread being the measurement's start and stop). No frame drop.

Turn: `analysis/harness/t67-turn.mp4` (15 s, Almorica 205° to 140° to 235° to 205°, stick at 0.7). The log's `fade: N Pieces fading at X degrees` lines show the set changing through the turn (0 at 141°, 3 at 161°, 2 at 209°, 1 at 229°).

Preview page: https://claude.ai/artifact/XtBZ2HqQ5hcv91ANZ6G95A (local copy `analysis/ticket67/page/index.html`): Almorica 180° before/after first, the clip, then one picture per remaining point (8 pictures).

## Comments

- 2026-12-07, the user, on ticket 66's probe (a small window faded around one cell): "that little window is not enough, and it's a bit confusing … primarily because it's a small selection and it's not really clear what we're seeing. I'm wondering if we can make that entire castle wall, for example, just disappear … So we just see the map through it entirely … Let's say you want to see that soldier across the wall and you wanted to target or attack a soldier that's on the other side of the map, but at that angle. You wouldn't be able to do this."
  The dispatcher proposed rules (whole walls 6+ steps above what they hide, a faint ghost, the cursor window kept for terraces, tops kept solid, the same rule at every angle). The user: "Question 21 might be too simplified to address the real problem … what happens when you go back to freeform camera? When does the wall rematerialize? What happens if there are no walls, but this time we're on a slope where there's many houses? Do all the houses count as walls? … how do you define something that is hidden? … If it's not faded enough, then we won't see anything … anything that isn't completely faded will just add confusion … the best way to deal with this is to provide samples via HTML and for me to pick a method … rather than proposing entire combinations, we provide small aspects one after another." So the "Decided" section above is replaced by the user's picks in ticket 69; build 67 from those.
- 2026-12-08, agent: built and checked in the game (sections above). The first in-game Figures were cut by whatever hid them: a unit's draw sets its own depth compare (record `0x1f`), now edited for the second draw. The probe's deletion was swept into commit 4e5cabd (ticket 70) by the other session; this ticket's commit is the code that replaces it. Waiting on the user's review of the page.

- 2026-12-08, the user: "67 accepted", and yes to the dispatcher's three questions: (Q36) the hillside town's cluttered fade (a whole raised grass block faded as one piece, its sides crossing the grass as see-through slabs) becomes ticket 71, a stricter piece test; (Q37) the faint figures stay at 0°; (Q38) the free turn swinging the view off the map when the cursor is off-centre becomes ticket 72.

- 2026-12-08, ticket 73: the faded Pieces were drawn with flag 0x02 cleared, taken for "depth writes" (ticket 66). In the game 0x02 is the depth test and 0x01 depth writes, so the faded layer was drawn over the solid map in front of it: on the hillside town at 200° the houses behind and below the front plateau showed as see-through slabs over its grass and cliff (the "raised grass block" in Findings above is that, not a Piece; ticket 71). `fade_group` now clears 0x01 instead. Figures are unchanged (they clear both). Details: `docs/camera-code.md`, "Render flags".
