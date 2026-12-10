# 90: Screenshots and a short clip for the mod page and the README

**What to build:** One set of pictures, used both on the Nexus page (ticket 91) and in the repo README (ticket 56): release grilling, 2026-12-08, Q13.
- About 6 screenshots: the same spot at 0° and turned; a turned view with the fade and a Figure; the Tilt raised; Hidden Sides from behind a castle wall; the Version Notice on the title screen.
- One short clip (20 to 40 s): a Free Turn round a map, a flick's Quarter Turn, the Tilt, Reset Camera. Captured at 1920×1080, 60 fps, without the harness's markers.

The agent captures candidates with the harness; the user picks on a preview page.

**Blocked by:** 83 (the Version Notice shot), 84

**Status:** ready-for-human (2026-12-10): awaiting the user's pick

## Notes

- Use test save 001 only (see `docs/testing.md`). The game runs muted.
- Pick maps the user has already painted where the shot shows Hidden Sides.
- Nexus wants a main image: name one candidate for it.

## Acceptance

- [ ] The user has picked the set on a preview page; the picked files are in the repo (e.g. `docs/media/`), named by what they show.

## Comments

- 2026-12-10: candidates filmed on Golyat only (a New Game, no save loaded or written), with the 0.9.0 zip plus ticket 96's fix and default settings. They wait for the user's pick on `analysis/ticket90/preview/index.html` in the `tor-90` worktree, and are not committed: the clip `build/media/free-camera-0.9.0.mp4`, and in `docs/media/` four GIFs and six stills. `rec` can now record 1920x1080 at 60 fps (`docs/testing.md`).
- Golyat has no castle wall, so `behind-a-wall.jpg` shows the map's far sides from behind instead.
- Suggested main image for Nexus: `same-spot-turned.jpg`.
- Seen while filming, not fixed:
  - At 90 degrees, the near house's see-through roof has a few small triangles where the backdrop shows instead of the roof.
  - At 180 degrees, a sliver of that house's dormer stays solid on its see-through roof; it shows with the Tilt raised.
  - At 180 degrees, Denam on his start cell is hidden behind a crate, with no Figure (a crate is a Map Object, not a Piece).
  - A Free Turn that ends a fraction off 0 degrees (359.7) looks like the Default View but keeps the houses see-through: only exactly 0 is solid. Reset Camera or a flick clears it.
