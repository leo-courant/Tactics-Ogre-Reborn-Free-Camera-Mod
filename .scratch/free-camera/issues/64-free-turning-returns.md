# 64: Free turning returns, as in Triangle Strategy

**What to build:** In Camera Mode the player turns the camera freely and it stays where they let go, at any angle. A quick flick of the stick still makes a Quarter Turn. This follows Triangle Strategy's battle camera ([ADR 0007](../../../docs/adr/0007-free-turning-as-in-triangle-strategy.md), which supersedes ADR 0005).

Decided by the user, 2026-12-07, in ticket 57's interview (Q1, Q5, Q6, Q7, Q14, Q15): "do exactly what triangle strategy does", with the closest equivalent Tactics Ogre allows and no over-engineering.

**Blocked by:** none. Game lane: this changes `mod/src/` and runs the game.

**Status:** in progress (2026-12-07)

## Controls

- **Controller, Camera Mode:**
  - Holding the right stick left/right turns the camera smoothly, and it stays exactly where it is let go (no settle).
  - A quick flick is one Quarter Turn, as today, and flicks chain.
  - A setting turns the flick off (on by default); then every push turns freely.
- **Keyboard and mouse:** hold Tab and move the mouse left/right to turn. R and T stay Quarter Turns.
- **Reset Camera** (L3 / F) puts the turn back to 0°, as today.
- **Settings** in `tor-free-camera.ini`: stick turn speed, mouse turn speed, invert mouse turn, and the flick switch. `settle_degrees` does not come back.

## Where to start

- Ticket 38 removed the Free Turn in `fa8a200` (follow-up `09e17ce`): `git show fa8a200 -- mod/src` shows what went. Everything downstream still handles any angle.
- `analysis/camera-grill/facts.md` section 3 lists what still works at in-between angles, and what was built later and never checked at rest at one.
- Units and map objects already show their nearest facing, switching 5° past halfway (ADR 0004). Camera-relative Input already rounds to the nearest quarter (`cursor.c`); give it the same 5° margin so it doesn't flicker at exactly 45°. A Bird's-eye View already turns by the nearest Quarter Angle.

## Acceptance

- [ ] The view rests at any angle until the player changes it or resets it. Flicks make Quarter Turns and chain, and the flick switch works.
- [ ] Tab + mouse turns freely; R and T, the wheel and F work as before.
- [ ] Checked at rest at the diagonals (45°, 135°, 225°, 315°) and at one odd angle (e.g. 20°), on Almorica and Golyat:
  - units and map objects stand on their cells;
  - the cursor hand and the AT label sit on their unit (ticket 45);
  - cursor following doesn't run off (ticket 41);
  - a long pan stays on the map (ticket 47);
  - the Bird's-eye View after a pan lands on the map (ticket 43);
  - the ground pivot holds (ticket 37);
  - Camera-relative Input moves the cursor up the screen.
  The ticket records how each was checked. 0° is not checked.
- [ ] Story rooms (ticket 40) and the floating maps' bases (34, 48, 50) were looked at, at one diagonal each.
- [ ] `GLOSSARY.md` (Quarter Angle, Quarter Turn, and a Free Turn entry), `docs/mod.md` and `mod/dist/README.txt` describe the controls.
- [ ] A plain preview page of in-game captures, saying at the top what is tested: Almorica and Golyat at the four diagonals and one odd angle, plus a short clip of a free turn and a flick.
- [ ] `mod/edits/` is not touched.

## Comments
