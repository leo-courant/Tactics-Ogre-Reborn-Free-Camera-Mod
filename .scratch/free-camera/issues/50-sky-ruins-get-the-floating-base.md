# 50: The bg021 sky ruins get ticket 34's floating base

**What to build:** The `bg021` sky-ruin maps (`_01` to `_04`, `_06`, `_99`) are floating islands, but ticket 34's floating test calls them ground. They get ticket 34's base (a flat, closed base per island) like the other floating maps.

Found by the agent on ticket 46 (2026-12-07): only `bg021_05`'s mesh is treated as floating. On the others, new walls go down to the map's lowest point instead of ending under each column; the see-through tiles hid that before ticket 46, and now the walls hang as long uneven curtains under the island at 180° (ticket 46's page, `analysis/ticket46/page/img/bg021_01_c0_t00-180-after.jpg`).

**Blocked by:** none

**Status:** needs-triage (2026-12-07): the dispatcher recommends ready-for-agent, for the same look as the floating maps the user accepted in ticket 34

## Notes

- The fix is likely in ticket 34's floating test (why these islands don't pass it), not a per-map list (no manual per-map steps).
- The user's painted tiles on `bg021_01`, `_03`, `_04` include see-through ones (ticket 46); painted tiles always win, so a base built under them must not change them.
- Comes after ticket 48 in the game lane if both are ready (both change `mod/src/hidden_sides.c`).
