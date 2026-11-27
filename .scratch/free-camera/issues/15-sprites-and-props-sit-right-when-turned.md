# 15: Sprites and props sit right when turned

**What to build:** At any Yaw Offset, units and sprite props (bushes, rocks drawn as billboards) stand on the cell they occupy. Reported by the user on 2026-11-27 from ticket 13's review page: at 135° on Almorica, characters look displaced and float in the air, and some bushes sit off their cells, one beyond the map's edge.

**Blocked by:** none (can be studied with `tools/memscan/turn.py`, as in 05 and 13)

**Status:** done (2026-11-27)

- [x] Find why: the offset is there with Hidden Sides off too, so it comes from the turned camera, not from ticket 13. One guess to test first: the game pushes each sprite a fixed distance toward the stock camera (+x, +z) so it draws in front of the cell's own walls. Once turned, that push points sideways or away from the camera. Others: an anchor or depth offset computed in screen space for the stock view.
- [x] Units and sprite props stand on their cells at every 45°, on Golyat and Almorica, shown before/after
- [x] Nothing changes at Yaw Offset 0
- [x] Decide with 06 where the fix lives (06 already checks unit facing; this is placement)

## Result (2026-11-27)

Review page: https://claude.ai/artifact/SzvFcg17U8c6SzsNpGNgUy. How it works: `mod/src/placement.c`; the game's side is in `docs/camera-code.md` ("Unit placement"). Captures in `analysis/harness/` (gitignored): `t15b-*` before and `t15a-*` after on Almorica (every 45°, clips `t15b-round.mp4` and `t15a-round.mp4`), `t15gb-*` and `t15ga-*` on Golyat, `t15a-bev*` in the left Bird's-eye View; the mod's log is `t15-mod.log`.

- **Why:** each frame the game queues every unit and sprite prop with one shared world offset (`0x35fcc0` → `0x3a2610`). Half of it comes from the angle between the view's "screen down" direction, laid flat, and a reference direction (1, 0, −1). That angle picks a cell corner from a table. The other half is a correction from the camera object. They cancel in the stock views. The mod turns only the view (ADR 0002), so they stop cancelling: measured (0, 0, −1) at 90°, (−1, 0, 0) at 270°, 0 at 0° and 180°. That's also why `turn.py`, which writes the camera object instead, left Denam off his cell at 180°. The guessed push toward the stock camera, the billboard axes, `sprite+0x54` and the front/back check weren't the cause: the axes turn with the view, and in the test Battle every unit sat at its cell centre with all its own offsets 0.
- **Fix:** `0x35fcc0` loads the reference with one `movaps xmm0, [rip+disp32]` (at `+0x1f`). The mod points it at its own 16-byte copy and turns that copy by the Yaw Offset whenever the frame camera's View build call builds a turned view (`yaw.c`, found by its return address). The game's data is never written.
- **Every 45°, Almorica and Golyat:** the offset matched its stock value bit for bit at every angle; units stand on their cursor brackets and over their shadows. Bushes and rocks are in the same draw list and are back on their cells too.
- **Yaw Offset 0 unchanged:** the copy then holds the game's exact bytes. The offset at 0° is identical before and after, and a before/after pixel diff at 0° shows only idle animation.
- **Bird's-eye View:** its stock offset is (0.145, 0, 0), and it stays that at 0°, 90°, 180° and 270°.
- **Where the fix lives (with 06):** its own module, fed by the yaw hook, next to `facing.c`. Facing and placement stay separate.
- **Saves:** all three save files byte-identical; game folder stock again.

### Open

- Units mid-move, attacking or knocked back weren't captured. The offset depends only on the camera, so they should be fine. The sprite's own `+0x30` motion offset (set by keyframe ops 2/3 at `0x2e3cb0`) is a world vector along (1, 0, −1), the stock screen's right, so a lunge or knockback may still slide the wrong way when turned. Check it when attacks are tested.
- Spell and effect sprites: not checked.

## Evidence

- Review page: https://claude.ai/artifact/1vHdDxSdxY4kKeuJCkSGvz, Almorica at 135°, in both the stock and the Hidden Sides image.
- Captures: `analysis/harness/t13b-135-*.png` (Almorica), `t13g-*` (Golyat), and the ticket 05 stills `m3f-*`, `m2-*` (gitignored).

## Comments

- 2026-11-27 (from 06): with the real hook (View build turned, game camera untouched), Denam sits on his cell at 180° but is pushed sideways at 90° and 270° (`analysis/harness/t06b-y090.png`, `t06b-y270.png`). Under `turn.py` (camera object written) he was off his cell at 180° too, so test with the mod, not `turn.py`. Leads from 06's facing research (ADR 0004, `docs/camera-code.md` Unit facing): three sprite draw paths mirror an extra offset `sprite+0x54` for odd directions (`0x2e2a51`, `0x2e236e`, `0x2e33e0`), and `0x2e2770` checks a front/back anchor table with the unturned direction. Facing is done in 06; this ticket is placement only.

- 2026-11-27: the user reviewed the page (https://claude.ai/artifact/SzvFcg17U8c6SzsNpGNgUy) and accepted what it shows. The open items above (attacks and knockback, spell and effect sprites) weren't on it.
