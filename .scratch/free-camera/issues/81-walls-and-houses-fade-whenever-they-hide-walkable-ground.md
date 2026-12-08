# 81: Walls and houses fade whenever they hide walkable ground

**What to build:** Today a Piece fades only while it hides the cursor or a unit (ticket 67), so the fade changes as the cursor moves. The user wants it simpler, with as much of the map visible as possible: a Piece fades whenever it hides any walkable ground from the current angle, wherever the cursor is. The fade then depends only on the view. It is worked out again as the view turns, with ticket 76's 10-degree hold and the 0.2 s fade. Nothing fades at 0°. Everything else stays as accepted: whole Pieces (ADR 0008, ticket 77 closed), 50% alpha in one layer, the dark caps and side caps, the depth test (73), and Figures for units that terrain hides.

Asked by the user, 2026-12-08 (dispatcher's Q45, "yes"), after ticket 77: "I just like the idea of just hiding things, honestly. As opposed to always calculating what should be transparent or not. ... it's not just about seeing the characters, but also the rest of the map to be able to plot. You're hiding a wall where maybe that could be a strategic push, or maybe there's a tactics ogre droppable card item you have to collect, but you don't see it because of that wall. We want maximum visibility without making the map look odd, so we just remove those elements that tend to block."

**Blocked by:** none for the offline check (offline lane). The port and the game check use the game lane.

**Status:** in progress (2026-12-08)

## What to do

1. **Offline, all 266 battle maps** (ticket 74's harness, the shipped `mod/src/fade.c` at HEAD with 73 and 76). Run the new rule at 45° to 315°. "Walkable ground" means every cell with a top (ticket 74's approximation). Decide up front how much of a cell must be hidden for it to count. Measure against today's rule:
   - play area still hidden;
   - share of the map fading;
   - see-through holes;
   - flicker over a full turn with the hold;
   - the decision's time.
   Flag maps that "look odd": for example, more than half the map's raised cells fading, or a map left bare.
2. **The same run with ticket 79's 11 × 11 opening** (buildings wider than 7 × 7 count as Pieces). The user's reason for this ticket ("remove those elements that tend to block") may cover them. Recommend one of the two.
3. **Short preview page:** at most 8 pictures, today vs the new rule (and the variant where it matters), on the maps where the difference is largest plus Almorica and the hillside town. Everything else as numbers.
4. **After the user's yes:** port it into `mod/src/fade.c` (simplify; drop what the cursor and units no longer need, but keep Figures). Check it in the game, together with ticket 74's step 5 spot checks: the worst maps of this run, and the raised ground of ticket 71 / 74's fault 4, which the user wanted looked at in the game after 73.

## Acceptance

- [ ] Offline table over all 266 maps and a preview page; the user picks.
- [ ] Ported; in the game: Almorica, the hillside town `bg000_50_c0_t00` and the worst flagged maps, at 90°, 180° and 270°, plus a turn; 60 fps; nothing fades at 0°.
- [ ] ADR 0008, ticket 69's spec, `docs/mod.md` and `GLOSSARY.md` updated.

## Comments
