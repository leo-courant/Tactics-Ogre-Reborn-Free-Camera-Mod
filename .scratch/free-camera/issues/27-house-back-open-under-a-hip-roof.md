# 27: A house's back is left open beside a hip roof

**What to build:** The back of a house next to a hip roof is closed, with no thin posts left standing in the gap.

Found by the user on 2026-11-28 in the editor, on `bg000_07_c0_t00` (28×30): "there is a hole in the map", between houses near a chimney.

**Blocked by:** none

**Status:** needs-triage

## What was found

- Around x = 22 to 23, z = 5 to 6, steps 16 to 22. Rendered offline at Yaw 180 and 270, the back of the house beside the chimney is open to the sky, with thin posts standing in the gap.
- The posts are new −x faces at x = 22.125 and 22.375: the generator stepping down a diagonal outline.
- The roof there is a hip: slope `n = (0, 0.63, 0.77)` from step 22 at z = 5 to step 19 at z = 6. The new −z face at z = 5 is only triangles (a gable shape), because the top just before z = 5 is another roof running diagonally.
- Guessed cause: diagonal outlines get no faces, since candidate planes run along x or z only (step 2 of `docs/hidden-sides-build.md`). Ticket 25 notes the same of an overhang's hip.
- Ticket 26's fix doesn't change it (the holes there are the same before and after).

## Open questions

- Close it with a face along the diagonal, or with axis-aligned faces stepped under it?
