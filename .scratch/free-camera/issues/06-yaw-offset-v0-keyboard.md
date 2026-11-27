# 06: Yaw Offset v0, keyboard

**What to build:** The first real slice of the mod. In a Battle, a debug key adds 15° of Yaw Offset through the game's own camera and another key does Reset Camera. The map turns around the point at the centre of the screen, unit sprites show the correct facing, and the cursor still selects the squares it appears to be over.

**Blocked by:** 04

**Status:** done (2026-11-27)

- [x] Pressing the debug key repeatedly turns the view in 15° steps, all the way around
- [x] The map rotates around the centre of the screen; what was centred stays centred
- [x] Unit sprites face correctly at several Yaw Offsets, shown in screenshots
- [x] Moving the cursor and choosing a square still picks the square shown under the cursor
- [x] Reset Camera returns the Yaw Offset to zero and leaves Bird's-eye View as the game has it
- [x] With the mod's Yaw Offset at zero, the game looks and behaves exactly as unmodded

## Result (2026-11-27)

How it works: `mod/src/yaw.c` and `mod/src/facing.c`; the game's side is in `docs/camera-code.md` (View build's inputs, the camera array, Unit facing). Decisions: ADR 0002 (confirmed), ADR 0004 (new). Review page (private artifact): https://claude.ai/artifact/SVC6tzoSESXezn2LQytrSw. Captures in `analysis/harness/` (gitignored): `t06-*` (first run), `t06b-*` (with facing), clips `t06b-round.mp4` (full turn) and `t06b-stock.mp4` (the stock Preset Views).

- **Keys:** `]` +15°, `[` −15°, `\` Reset Camera (`docs/mod.md`, Debug keys). They act on the battle camera only.
- **Hook:** View build's entry jumps to the mod. For the battle camera (the first of the game's five camera objects) with an offset set, the mod hands View build a copy whose eye, up and forward are turned about the vertical axis through the target. Offset 0 passes the game's own camera straight through.
- **Turns about the centre of the screen**, in 15° steps, all the way round; Denam stays centred at every step (`t06b-y*`, clip).
- **Picking:** at 90°, a left click highlights the square under the pointer (`t06-click90a.png`). The cursor bracket is drawn in the world, so the D-pad cursor's square is the one shown.
- **Facing:** unit sprites never look at the camera; the frame comes from the unit's world direction through a table in the sprite data. The mod rotates those tables by the nearest quarter turn (ADR 0004). At 90°, 180° and 270° each unit shows the matching frame; back at 0° the stock frames return (`t06b-y000/090/180/270`).
- **Reset Camera** returns to 0 from the Default View and from a Bird's-eye View at 90°, leaving the Bird's-eye View in place (`t06-bev0`, `t06-bev90`, `t06-bevreset`).
- **Offset 0 is unmodded by construction:** View build gets the game's own camera pointer, and the sprite tables are either never written or written back from the saved original. No pixel diff was taken.
- **Saves:** all three save files byte-identical; game folder stock again.

### Open

- **Sprites sit off their cells at 90° and 270°** (sideways from the cursor box; right at 180° with the mod). Ticket 15, with notes added there.
- **Facing lag:** a sprite changes frame at its next keyframe, up to about 0.25 s when idle. Fine for 15° key steps; ticket 08's animated Quarter Turns may want it immediate (ADR 0004 says how).
- **For 07:** camera slots seen: 2 on the title screen, 1 from the save list, 4 then 0 when the Battle starts. The sprite tables stay turned while the offset is non-zero, even outside a Battle, so 07's Reset Camera at each Battle start (or on leaving one) should cover it.

## Comments

- 2026-11-27 (from 05): past about 135°, maps go see-through where their Hidden Sides lack faces (`docs/hidden-sides.md`). That's expected until 13 and 14 land, so judge this ticket on the camera, not on the missing faces. Unit facing frames weren't checked in 05; check them here.
