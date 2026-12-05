# 21: Brazier glow shows through walls

**What to build:** When the camera is turned, a light's glow (the Almorica braziers' halos) shows only where its brazier can be seen, not on the far side of a wall that stands in front of it.

Found in ticket 14 (2026-11-28). With the gate and banner gone from Almorica's castle back, two soft orange glows were still on it at 180°.

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## What is known

- **Not in the wall's tiles or colours.** The glows sit at the same place on the back with ticket 16's tiles and with ticket 14's, and the near light keeps the front's glowing vertex colours off the back (`hs.py farlight` brings those back, as a second, larger glow).
- **They move across the wall as the camera turns**, and at 160° one shows on the tower's side, a different wall. So they are drawn at the braziers' positions, over the geometry in front: a halo sprite drawn without depth test, or one whose depth is the map's stock geometry, which has no back faces. Captures: `analysis/harness/t14a-180-on.png`, `t14a-160-on.png`, `t14a-200-on.png`.
- Almorica's map objects include a brazier stand and two strips of 8 torch-flame frames (ticket 18). The halo may be part of the flame sprite or a separate effect.
- In the Default View the braziers stand in front of the castle, so stock play never shows the problem.

## Questions

- Which draw makes the halo, and does it test depth? A RenderDoc-style capture, or the sprite draw list from ticket 15.
- If it doesn't test depth: can the mod turn depth testing on for it, now that the walls behind are solid? Or hide a halo whose brazier is behind a Hidden Side?

## Note (2026-11-28)

Not something the paint editor (ticket 19) can fix: the glow is drawn after the map, at the brazier, whatever texture the wall has.

## Findings (2026-11-28, in the game at Almorica, 180°)

Captures and dumps in `analysis/harness/t21-*` and `analysis/t21-*.txt` (gitignored).

- **The draw.**
  - A trace of the draw recorder (`0x1a0ce0`) for 4 s listed every caller.
  - NOP-ing one call at a time showed the halo is the quad helper `0x4aa270` (call at `0x4aa3a4`, 2 draws a frame, one per brazier), called from the effect renderer at `0x50c94f`. With it off, the glow is gone and nothing else changes.
  - Its neighbours: `0x39a4b7` and `0x39a586` draw the cursor, `0x2dae78` the backdrop.
- **The quad is a stock-facing billboard.**
  - At draw time the world matrix (global `0xf34600`, command `0x16`) is the billboard rotation from `0xf34440` times about 4.7, placed at each brazier: (2.5, 5.55, 10.5) and (2.5, 5.55, 4.5).
  - `0xf34440` (and the effect camera `0xf34400`, written at `0x501405`) hold the **Default View's** axes, even at a Yaw Offset of 180°.
  - So after a turn, the halo is a 6.6-unit card tilted through the scene, and it looks squashed.
  - The global view matrix `0xce1af0` also read as the stock one while the map drew turned. The effect system seems to copy its camera from there, a path the mod's View build hook doesn't reach (ADR 0002). Not confirmed.
- **No depth test in effect.**
  - The halo shows as a whole disc, unclipped, although the card passes through the one-cell-thick wall (x 1 to 2) behind the braziers.
  - The quad helper records command `0x13` with two flags from its material (`+0x28` bits 0 and 1, via the table `0x696e50`); the halo passes 1, 1. The renderer keeps them at `+0x980188`/`+0x980189` and builds a state from their inverse.
  - Forcing 0, 0 changed nothing on screen. Either `0x13` isn't depth, or this pass has no depth to test.
  - In stock play nothing is ever between the camera and a brazier, so it never shows.
- **Side issue, filed as ticket 22:** a left-stick pan at 180° ran the camera off the map and left the battle camera's target at y ≈ 3·10⁷. `F` (Reset Camera) didn't recover it. Writing a sane target did.

## Fix options

1. **Hide a halo the map hides.** When the Yaw Offset isn't 0, hook the call at `0x50c94f`: take the brazier's position from the world matrix, cast a ray to the camera against the map mesh and its new faces (both of which the mod has), and skip the draw if it's blocked.
   - A short fade avoids a pop at corners.
   - Yaw 0 stays stock.
   - It applies to every effect drawn through this path (spells too), which is arguably right.
2. **Make effects face the turned camera.** Find where the effect camera (`0x501405`'s input) comes from, and hand it the turned view.
   - The halos and every other billboarded effect would then look right at any angle, not squashed.
   - This doesn't hide them behind walls by itself, so it's on top of 1, not instead.
3. **Leave it** as a known limit in the readme.

## Result (2026-11-28): option 1, effects the map hides fade out

The user chose option 1 (hide a halo the map hides). Option 2 (effects face the turned camera) is left for later.

- **`mod/src/glow.c`** redirects the effect renderer's quad call (`0x50c94f` → `0x4aa270`, found by pattern) and reads the world matrix global (`0xf34600`, through the `lea` at `0x50c6f7`).
  - When the frame's view is turned, it casts a ray from the emitter (the world matrix's translation) toward the eye. `yaw_frame_to_eye` in `yaw.c` gives the direction.
  - The ray is tested against the loaded map mesh and its Hidden Sides (`hidden_sides_ray_blocked` in `hidden_sides_hook.c`), counting only faces turned toward the eye, the ones the game draws.
  - While blocked, the quad fades over 0.12 s (colour scaled; up to 16 emitters followed) and fades back the same way.
  - With no turn, or an emitter at the origin, the call goes through untouched.
- **In the game at Almorica** (captures `analysis/harness/t21c-*`, clip `t21-turns.mp4`). Each A/B is in the same frame, with the call pointed back at the game's helper in memory for the stock picture:
  - At 180° and 270°, both halos showed through the castle back without the fix, and none show with it.
  - At 90° and 0° the braziers are in view and keep their glow, the same as stock.
  - Quarter turns through all four angles: no glow through the wall in any frame.
- Saves unchanged; game folder stock again.
- Preview: https://claude.ai/artifact/8E86U89EayqyyhfEnBQAiN
- **Not checked:** spell effects (also drawn through this path: they now fade when the map hides their centre, which is the intended behaviour) and other maps with braziers.

## Comments

- 2026-12-06, the user: "For ticket 21, we're good."
