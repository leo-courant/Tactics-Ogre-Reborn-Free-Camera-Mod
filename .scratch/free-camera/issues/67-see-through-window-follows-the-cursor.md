# 67: A see-through window that follows the cursor

**What to build:** Whatever stands between the camera and the cursor's cell is drawn see-through, so the player sees what is behind a wall, as in Triangle Strategy and Disgaea. The same goes for the acting unit and its target when they're hidden. The window moves with the cursor, at every angle, and opens only when something actually hides those cells.

Decided by the user, 2026-12-07, in ticket 57's interview (Q3, Q10, Q11, Q12, Q13, Q16). The user's words: "you have this understanding that the wall blocking is still there, but it's see-through for you to see what happens through it."

**Blocked by:** 64, 66, 69 (the user picks each aspect from samples first).

**Status:** ready-for-agent (2026-12-07)

## Decided

- **The look follows ticket 66's answer:**
  1. a real fade if the game can blend the map;
  2. otherwise a fine screen-door (a checker of cut-out texels) that keeps the wall's shape and colours;
  3. a clean hole only if the screen-door looks bad. Then the preview shows both.
- **What opens:** what lies between the eye and the cursor's cell, the acting unit and its target. It is recomputed as the cursor moves, during a turn too.
- **Which faces:** it works on whatever the map draws: the game's faces and Hidden Sides, however ticket 58's tickets end up generating them. It doesn't wait on them, and it changes neither Hidden Sides nor `mod/edits/`.
- **Every angle:** this includes 0°, where it only opens when something hides the cursor, so most of the time nothing changes.
- **Units hidden elsewhere stay hidden.** No outlines through walls; that would be a later ticket if the user misses it.
- **No Direct3D 11 hook** (ADR 0003).

## Where to start

- The hook already draws a turned view without some of the game's triangles, and adds its own (ticket 34's hide list).
- It already has ray tests against the map and Hidden Sides (`hidden_sides_ray_blocked`, the grid walk used by `glow.c`).
- Ticket 49's lattice pictures show a whole-map screen-door: `analysis/ticket49/page/img/*-l-*`.

## Acceptance

- [ ] One proposal for the window's size and shape, self-checked: the cursor's cell and a unit on it are visible at every angle. Nothing far from the cursor opens.
- [ ] In-game, with the cursor walked behind a wall:
  - Almorica 180° (behind the castle);
  - `bg019_04` 180° (walled yard);
  - one floating map;
  - one diagonal.
  No visible frame drop.
- [ ] A plain preview page of in-game captures and one clip, saying at the top what is tested.
- [ ] `docs/mod.md`, `GLOSSARY.md` (a term for the window) and an ADR if the approach needs one.

## Comments

- 2026-12-07, the user, on ticket 66's probe (a small window faded around one cell): "that little window is not enough, and it's a bit confusing … primarily because it's a small selection and it's not really clear what we're seeing. I'm wondering if we can make that entire castle wall, for example, just disappear … So we just see the map through it entirely … Let's say you want to see that soldier across the wall and you wanted to target or attack a soldier that's on the other side of the map, but at that angle. You wouldn't be able to do this."
  The dispatcher proposed rules (whole walls 6+ steps above what they hide, a faint ghost, the cursor window kept for terraces, tops kept solid, the same rule at every angle). The user: "Question 21 might be too simplified to address the real problem … what happens when you go back to freeform camera? When does the wall rematerialize? What happens if there are no walls, but this time we're on a slope where there's many houses? Do all the houses count as walls? … how do you define something that is hidden? … If it's not faded enough, then we won't see anything … anything that isn't completely faded will just add confusion … the best way to deal with this is to provide samples via HTML and for me to pick a method … rather than proposing entire combinations, we provide small aspects one after another." So the "Decided" section above is replaced by the user's picks in ticket 69; build 67 from those.
