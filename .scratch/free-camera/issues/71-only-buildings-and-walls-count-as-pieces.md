# 71: Only buildings and walls count as pieces

**What to build:** A stricter test for what counts as a piece, so that wide raised blocks of ground stay solid like terrain, and only buildings, walls, towers and similar narrow raised things fade. The fade itself (ticket 67) stays as built.

Asked by the user, 2026-12-08 (dispatcher's Q36, "yes"): on the hillside town `bg000_50_c0_t00` at 200°, ticket 67 fades a whole raised grass block as one piece. Its sides show as see-through slabs crossing the grass and the units on it, which clutters the view. Picture: `analysis/ticket67/page/5-town200.jpg` (page https://claude.ai/artifact/XtBZ2HqQ5hcv91ANZ6G95A).

**Blocked by:** none. Previews first, the user decides; then the port into the mod.

**Status:** in progress (2026-12-08): previews first; nothing goes into the mod before the user has judged them

## Today's rule (ticket 69, pick 1)

A cell standing 2+ steps above the map's heights, smoothed over a square, is part of a piece; side-touching such cells make one piece (`mod/src/fade.c`, offline reference `analysis/ticket69/src/fade.c`). Wide plateaus are meant to count as ground, but this grass block passes.

## What to do

1. **Offline (offline lane, no game):** find a test that keeps the grass block solid and still fades:
   - Almorica's castle wall;
   - the walled yard's wall;
   - the hillside town's houses;
   - the floating map's pieces.

   Candidates: the piece's width (narrow vs. wide), the share of its tops that are standable ground, the textures of its tops (roof and wall vs. grass), or a larger smoothing square. Pick one, check it on ticket 69's six scenes, and on 20 or more other battle maps for things that wrongly stop or start fading.
2. **A short preview page** (the user's rule: only what matters, about 8 pictures at most, the rest as numbers): the hillside town before/after first, then one picture per other scene that changes.
3. **After the user accepts:** port the test into `mod/src/fade.c`, check it in the game on the hillside town and Almorica, and add one in-game before/after to the page.

## Acceptance

- [ ] Offline: on the hillside town at 200° the raised grass stays solid, and units it hides show as figures. The other five scenes keep their walls and houses fading. A numbers table covers the 20+ other maps.
- [ ] The user has accepted the preview.
- [ ] In the game: the same, at 60 fps. `GLOSSARY.md` and ADR 0008 updated if the meaning of "piece" changes.

## Comments
