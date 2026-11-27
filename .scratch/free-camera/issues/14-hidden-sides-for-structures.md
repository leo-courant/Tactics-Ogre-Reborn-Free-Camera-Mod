# 14: Hidden Sides for structures

**What to build:** Buildings, walls and other structures look solid from every Yaw Offset. The Almorica castle walls, which are fronts with nothing behind them, get a back. House backs stop being stretched roof slopes where they shouldn't be. Any prop found in 12 to lack sides gets them too. The approach comes from 12. Structures are authored models rather than tiles, so this may need a different technique from 13 (for example, a back built from the front face's texture).

**Blocked by:** 12

**Status:** needs-triage (shape it once 12 has answered)

- [ ] At Almorica, the castle reads as a solid castle at 135°, 180°, 225° and 270°, shown before/after
- [ ] Golyat's houses look like houses from behind
- [ ] New faces take their texture from the game's own data at runtime; the mod ships none
- [ ] With a Yaw Offset of zero, the Default View looks exactly as unmodded
