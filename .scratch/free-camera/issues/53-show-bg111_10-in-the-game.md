# 53: Show bg111_10 in the game: every angle, and a video of the turns

**What to build:** A page (plain HTML, private artifact) that shows `bg111_10_c0_t00` in the game as the mod draws it today, with the user's own edits file (the floating bridge from ticket 48, kept at the user's request in commit b115c88): screenshots at the four Quarter Angles, and a video of the camera turning from angle to angle.

Asked by the user, 2026-12-07, after seeing ticket 48's grid of in-game shots: "show it to me in an html, all screenshots plus a video of the camera going from angle to angle".

**Blocked by:** none (game lane: after ticket 50)

**Status:** in progress (2026-12-07)

## What the page holds

- A statement at the top: what is shown (the mod at its current commit, the user's `mod/edits/` as exported by `make install`, the map file swapped in for Almorica's for one session), and what isn't.
- Screenshots at 0°, 90°, 180°, 270°, at the game's closest zoom and at its farthest, so the whole map shows; full size, each labelled with the angle as the game counts it.
- A video (MP4, played in the page with controls) of the camera turning 0° → 90° → 180° → 270° → 0° with a pause of about 2 s at each angle, at the farthest zoom; and one at the closest zoom if it fits.
- Ticket 48's earlier shots (`analysis/harness/t48-on-*.png`) are not reused: everything new, from today's build.
