# 07: Yaw Offset survives the game's camera

**What to build:** The Yaw Offset stays applied whenever the game moves the camera by itself during a Battle: snap-backs to the Default View, the camera following an action or attack, and any automatic view switches found in 02. A Reset Camera happens automatically at the start of each Battle. Story scenes inside a Battle show the Default View, and the player's Yaw Offset comes back when control returns. How the Yaw Offset applies in Bird's-eye View is decided with the user using 02's findings (design question Q29), then built.

**Blocked by:** 06

**Status:** done (2026-11-28)

- [x] After a snap-back, an action or an attack camera move, the view returns to the player's Yaw Offset
- [x] Each Battle starts with a Yaw Offset of zero
- [x] Story scenes inside a Battle play in the Default View, and the Yaw Offset is restored afterwards
- [x] The user has decided the Bird's-eye View behaviour, and it is recorded in `GLOSSARY.md` or an ADR
- [x] That Bird's-eye View behaviour works in game
- [x] The Yaw Offset carries over from turn to turn

## Result (2026-11-28)

Review page: https://claude.ai/artifact/SgXYH79FzhC9K1F8NKiFf6. How it works: the comment at the top of `mod/src/yaw.c`; the camera slots are in `docs/camera-code.md`, and the decision is in `GLOSSARY.md` (Bird's-eye View) and ADR 0002. Captures in `analysis/harness/` (gitignored): `t07-ai90.mp4` (first build: Meditate unturned), `t07-ai90b.mp4` (AI turns and Meditate turned), `t07-story.mp4` (into and out of a story line at 90°), `t07-bev30.mp4` (Bird's-eye View at a Yaw Offset of 30°); the mod's log is `t07-mod.log`.

- **The game's cameras:** slot 0 is the battle camera, slot 3 plays actions and skills, slot 1 story scenes and dialogue, slot 2 the title and stronghold screens, and slot 4 the 0.3 s move between them. The hook turns slots 0 and 3 and leaves 1 and 2 alone. Slot 4 keeps whatever was in effect, and the turn eases in or out over 0.3 s when the frame's camera changes. Unit facing and placement follow the turn actually applied, so story scenes show stock facings.
- **Snap-backs, AI moves, actions:** the Default View snap-back and AI moves are on slot 0 and stay turned. Warren's Meditate (slot 3) now plays turned too; with the first build it played in the stock view.
- **Battle start:** the battle camera's active flag (`+0x18f`) rises during the pre-battle scene and stays set through every story line. Its rise is a Reset Camera: a Yaw Offset of 90° set at the stronghold was 0 when the Battle began. Its fall (Battle end) is a Reset Camera too, but it wasn't seen in game: "Return to Title" makes a Quick Save, so it wasn't used.
- **Story scenes:** the guests' tutorial lines and Bapal's lines play in the Default View, and the turn comes back afterwards, eased.
- **Bird's-eye View (Q29, decided by the user 2026-11-27):** turns by the Quarter Angle nearest the Yaw Offset, with hysteresis at 45°. While the game animates a view step, the turn blends by the camera's tilt (30° Default, 84° Bird's-eye), so the step stays smooth. At 30°, the Bird's-eye View's grid is square to the screen, and stepping back returns to 30°.
- **Turn to turn:** the turn held from Denam's first turn through the AI turns and dialogue to his second turn.
- **For 09:** `yaw.h` has `yaw_offset_degrees()` and `yaw_view_degrees()`, the turn the frame's view actually got.
- **Saves:** all three byte-identical; game folder stock again.

### Open

- The Battle-end reset is untested in game (above). If the flag didn't fall, nothing would show: outside a Battle only slots 1 and 2 draw, which never turn (unit facing follows the applied turn, so it's stock there too), and the next Battle's start resets the offset.
- Each story line now swings the map to the Default View and back over 0.3 s. If that is too busy, the turn could stay applied in story scenes instead.

## Comments

- 2026-11-27 (from 06): the game has five camera objects (`docs/camera-code.md`); slot 0 is the battle camera and the only one the mod turns. Seen in 06's run: slot 2 on the title screen, slot 1 from the save list, slot 4 then slot 0 as the Battle starts. Unit facing is turned by rewriting shared sprite tables (ADR 0004), which stay turned while the offset is non-zero, even outside a Battle; the Reset Camera at each Battle's start (or end) covers that.
