# 15: Sprites and props sit right when turned

**What to build:** At any Yaw Offset, units and sprite props (bushes, rocks drawn as billboards) stand on the cell they occupy. Reported by the user on 2026-11-27 from ticket 13's review page: at 135° on Almorica, characters look displaced and float in the air, and some bushes sit off their cells, one beyond the map's edge.

**Blocked by:** none (can be studied with `tools/memscan/turn.py`, as in 05 and 13)

**Status:** needs-triage

- [ ] Find why: the offset is there with Hidden Sides off too, so it comes from the turned camera, not from ticket 13. One guess to test first: the game pushes each sprite a fixed distance toward the stock camera (+x, +z) so it draws in front of the cell's own walls. Once turned, that push points sideways or away from the camera. Others: an anchor or depth offset computed in screen space for the stock view.
- [ ] Units and sprite props stand on their cells at every 45°, on Golyat and Almorica, shown before/after
- [ ] Nothing changes at Yaw Offset 0
- [ ] Decide with 06 where the fix lives (06 already checks unit facing; this is placement)

## Evidence

- Review page: https://claude.ai/artifact/1vHdDxSdxY4kKeuJCkSGvz, Almorica at 135°, in both the stock and the Hidden Sides image.
- Captures: `analysis/harness/t13b-135-*.png` (Almorica), `t13g-*` (Golyat), and the ticket 05 stills `m3f-*`, `m2-*` (gitignored).
