# 67: Walls and houses fade out of the way

**What to build:** When a wall, house, tower or other built piece hides the cursor's cell or a unit, the whole piece fades to half strength, so the player can see and target what is behind it. Plain terrain never fades; a unit it still hides is drawn through it as a faint figure. Everything follows the user's picks in ticket 69, whose section "### Ticket 67's spec" is this ticket's spec: read it whole.

Asked by the user in ticket 57's interview (Q3, Q10, Q11), changed after ticket 66's probe (Comments below), and specified one aspect at a time from samples in ticket 69 (picks 1 to 5, 2026-12-07).

**Blocked by:** 64, 66, 69 (all done).

**Status:** ready-for-agent (2026-12-07)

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

- [ ] In the game, at rest and while turning freely, with the cursor walked behind a wall:
  - Almorica 180° and 135° (the castle wall);
  - `bg019_04` 180° (the walled yard, including a unit on the wall walk);
  - the hillside town `bg000_50` around 200° (houses fade; the front cliff stays whole; figures show);
  - one floating map;
  - one odd free angle.
  No visible frame drop.
- [ ] A 0° frame on a map where the game's own view hides a unit: nothing fades, and the figure shows.
- [ ] A plain preview page of in-game captures and a clip of a turn, saying at the top what is tested.
- [ ] `mod/src/blend_probe.c` is replaced or folded in; nothing of the probe is left switched off for no reason.
- [ ] `docs/mod.md`, `GLOSSARY.md` (terms for a faded piece and a figure), and an ADR for the approach.

## Comments

- 2026-12-07, the user, on ticket 66's probe (a small window faded around one cell): "that little window is not enough, and it's a bit confusing … primarily because it's a small selection and it's not really clear what we're seeing. I'm wondering if we can make that entire castle wall, for example, just disappear … So we just see the map through it entirely … Let's say you want to see that soldier across the wall and you wanted to target or attack a soldier that's on the other side of the map, but at that angle. You wouldn't be able to do this."
  The dispatcher proposed rules (whole walls 6+ steps above what they hide, a faint ghost, the cursor window kept for terraces, tops kept solid, the same rule at every angle). The user: "Question 21 might be too simplified to address the real problem … what happens when you go back to freeform camera? When does the wall rematerialize? What happens if there are no walls, but this time we're on a slope where there's many houses? Do all the houses count as walls? … how do you define something that is hidden? … If it's not faded enough, then we won't see anything … anything that isn't completely faded will just add confusion … the best way to deal with this is to provide samples via HTML and for me to pick a method … rather than proposing entire combinations, we provide small aspects one after another." So the "Decided" section above is replaced by the user's picks in ticket 69; build 67 from those.
