# 80: The generator's cut-out reads clamp the atlas, which `bg111_01` overruns

**What to build:** The generator reads a texel's cut-out alpha with the texture coordinate wrapped, as the game draws it, not clamped to the atlas's edge.

Found on 2026-12-08 by ticket 75's agent.
- `bg111_01_c0_t00` is the only one of the 398 map files whose texture coordinates go past the atlas's edge: 479 of its 3,446 triangles, u up to 1.91. The game repeats the atlas there.
- Ticket 75 made the editor and `tools/mapview/check.c` wrap.
- The generator's cut-out reads (`cut_texel` and the others) still clamp, so on those triangles they read the atlas's see-through edge instead of the texel the game shows.
- The output for `bg111_01` looks even today, so this is a correctness fix with no known visible fault.

**Blocked by:** none

**Status:** ready-for-agent (2026-12-08): low priority

## Acceptance

- [ ] Every alpha or texel read in `mod/src/hidden_sides.c` wraps u and v the way the game does.
- [ ] Every map file other than `bg111_01_c0_t00` is byte-identical, with and without masks.
- [ ] On `bg111_01`, any change is listed by cell and angle, with a before/after picture for each one that shows.
- [ ] Ticket 59's checks don't get worse there.

## Comments
