# 95: A hole in Golyat's turned view

**What to fix:** The user's screenshot of Golyat (`bg000_01_c1_t00`) at 188° (Steam screenshot `20261208182939_1.jpg`, 2026-12-08 18:29) shows the map's near side as a flat dark-brown band with a stepped bottom edge, and a notch in it where the backdrop shows through (below the canal, between the stone path and the crates). The tall dirt wall on the left is whole. The offline render of today's generator at the same angle (`tools/mapview`, `analysis/ticket95/page/`) has no hole and no brown band: the near side is textured dirt down to the map's foot. So what the game shows comes from something drawn only in the game. Probably the fade (ticket 67): 3 Pieces (Golyat's houses) were fading at that moment, and the fade's caps are flat, the colour of the Piece's top texel darkened, which looks like that brown.

Reported by the user, 2026-12-08 ("weird hole in map").

**Blocked by:** none

**Status:** in progress (2026-12-08): this session

## What to do

1. In the game, Golyat at 188° and the other turned angles: capture with the fade on and off (`tools/memscan/fade.py on=0`), and with the Hidden Sides off (`tools/memscan/hs.py`), to find which part draws the band and leaves the hole.
2. Fix the cause in the mod, not per map. Check the fix on the other maps the fade touches.

## Acceptance

- [ ] Golyat at 188° shows no hole: the near side is the map's own dirt wall, as offline.
- [ ] The fade still works as in tickets 67, 76, 81 and 82 (houses hiding ground fade, caps close them).
- [ ] 60 fps.

## Comments
