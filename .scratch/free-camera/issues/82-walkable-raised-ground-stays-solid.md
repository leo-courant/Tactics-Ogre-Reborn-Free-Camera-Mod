# 82: Walkable raised ground stays solid

**What to build:** Since ticket 81, every Piece that hides walkable ground fades at every turned angle. That includes blocks of raised ground: a terrace, a raised floor, a cliff's rim that you can walk onto. On `bg320_64_c4_t00` at 45°, 5 of the 12 fading Pieces are raised floor, so the ground the units stand on turns half see-through and the map reads as muddy (ticket 81's in-game page, pictures 6 and 7). Use ticket 71's ground test so these Pieces stay solid: from the ground beside a Piece, if you can step onto two thirds of its cells without ever stepping up, it is ground, not a Piece. Walls and houses keep fading as in 81. Units hidden behind raised ground show as Figures, as with any terrain.

Asked by the user, 2026-12-08 (dispatcher's Q48, "yes"). The ground test's definition and offline code are in ticket 71 ("The ground test (picked)", `analysis/ticket71/`). Ticket 74 measured it under the old rule: 767 of 2,130 Pieces became ground, on 223 maps, with the hidden play area up 1.0 point on average.

**Blocked by:** none (offline first, then the game lane).

**Status:** in progress (2026-12-08)

## What to do

1. **Offline, all 266 maps,** with ticket 81's rule as shipped:
   - how many Pieces become ground;
   - play area hidden, with and without the test;
   - share of the picture faded, and ticket 81's "veil" flag (more than half the picture faded);
   - holes, flicker with the hold, and the decision's time.
   Check that no house or wall is taken for ground: list the largest Pieces the test turns into ground, and look at a few.
2. **Port** into `mod/src/fade.c`, computed once per map when the Pieces are built. Check it offline against step 1 (0 differences).
3. **In the game:** `bg320_64_c4_t00` at 45°, `bg019_01_c1_t00` at 315°, Almorica and the hillside town at 180°; 60 fps; nothing fades at 0°.
4. **Short preview page:** at most 6 pictures, ticket 81 vs now; the rest as numbers.

## Acceptance

- [ ] Offline numbers over all 266 maps; no wall or house turned into ground among the largest cases.
- [ ] Ported, offline match 0 differences, in-game checks as above.
- [ ] ADR 0008, ticket 69's spec, `docs/mod.md` and `GLOSSARY.md` updated.

## Comments
