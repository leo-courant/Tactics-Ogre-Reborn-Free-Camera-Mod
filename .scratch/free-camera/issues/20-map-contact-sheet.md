# 20: Contact sheet of every map's Hidden Sides

**What to build:** One page showing every battle map offline at four Yaw Offsets (for example 45°, 135°, 225°, 315°), textured, with its Hidden Sides, so the user can flag the maps that look wrong instead of an agent guessing which to check. The flagged maps feed ticket 19.

Agreed with the user on 2026-11-28, during ticket 14.

**Blocked by:** none

**Status:** wontfix (2026-11-28): folded into ticket 19. The user paints every map in the editor, so the editor's map list (with a done/not-done mark per map) replaces a separate rendered sheet.

## Notes

- `tools/hstest/render.c` already draws a map textured from any Yaw (`render VERTS NEW YAW OUT ATLAS`). The atlas comes from `tools/hstest/atlas.py`, which needs Pillow (a venv outside the repo works; on 2026-11-28 the sandbox's Python had none).
- 398 files, some of them variants of one map (`_t00`, `_t10`, `_t20`). Grouping variants would shrink the sheet.
- The sheet shows decoded game textures: keep the images local (analysis/, gitignored), or publish the page only privately for the user.
- Useful extras: a before/after toggle per map (`hstest ... t16` vs today), and each map's stats line (pieces, misfits, castle tiles replaced or kept).
