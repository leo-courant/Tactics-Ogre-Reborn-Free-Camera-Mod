# 76: Side caps and a 10-degree hold for the fade

**What to build:** The two rule fixes ticket 74 checked offline on all 266 battle maps, ported into `mod/src/fade.c`:

1. **Side caps.** When a Piece fades, its cap (the dark cross-section where its fade starts, ticket 69's pick D) also closes the Piece's sides where it meets ground that stays solid above that height: for each Piece cell and each side neighbour, if the neighbour is solid higher than the cell's fade start (a cell outside the Piece: its top; a cell of the same Piece: its own fade start), a dark wall on the shared cell edge, from the cell's fade start up to that height (no higher than the cell's own top), facing into the Piece cell, drawn opaque with the caps and only while the Piece fades. Today the map has no face there, and a faded Piece opens a window into the inside of the ground (the backdrop shows through).
2. **A 10-degree hold.** A Piece that stops hiding the cursor or a unit keeps fading until the view has turned 10 degrees past the angle where it last hid. Today the rule is worked out again at every angle, and a Piece can blink (fade, come back, fade) within 5 degrees of turn.

**Blocked by:** 73 (same file, game lane)

**Status:** ready-for-agent (2026-12-08): the user said yes to both (Q41)

## Ticket 74's offline numbers (all 266 maps, 45 to 315 degrees, a unit on every cell, depth test on)

- Side caps: maps with 1%+ of the picture see-through inside the map, at the worst angle: 241 → 34; on average over the angles, 3.10% → 0.18% of the picture. The play area hidden is unchanged on every map (the side caps lie on the surface of solid ground). Picture: `analysis/ticket74/page/1-holes.jpg`. Offline code: `analysis/ticket74/src/render.c`, `SIDECAP=1`.
- The hold: cursor cells that see a blink over a full turn (every 5 degrees), 21.5% → 3.3%; maps where a quarter of the cursor cells do, 95 → 1. Over a turn, 4.11% → 4.52% of the play cells fading on average. Offline code: `analysis/ticket74/src/sweep.c` (flicker, `hold 2`). Picture: `analysis/ticket74/page/2-flicker.jpg`.

## Acceptance

- [ ] Both in `mod/src/fade.c`; the hold measured in degrees of view turn, in both turning directions; nothing changes at rest or at 0°.
- [ ] In the game: `bg320_53_c5_t00` at 90° (side caps: no pale slabs), `bg007_02_c0_t00` turning 150° to 200° with the cursor at (9, 9) (no blink of the keep's wall). 60 fps.
- [ ] A short preview page, before/after, at most 8 pictures.
- [ ] ADR 0008 and ticket 69's spec updated (the cap closes the sides; the hold).

## Comments

- 2026-12-08, the user: "yes to Q41, Q42 and Q43". Q41: side caps and the 10-degree hold, both ported in ticket 76 after 73. Q42: ticket 77 explored now, offline samples for the user to pick from, one aspect at a time. Q43: ticket 79 left for now (hidden units already show as Figures); looked at again in the game after 73.
