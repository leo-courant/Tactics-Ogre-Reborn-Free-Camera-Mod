# 21: Brazier glow shows through walls

**What to build:** When the camera is turned, a light's glow (the Almorica braziers' halos) shows only where its brazier can be seen, not on the far side of a wall that stands in front of it.

Found in ticket 14 (2026-11-28). With the gate and banner gone from Almorica's castle back, two soft orange glows were still on it at 180°.

**Blocked by:** none

**Status:** ready-for-agent (2026-11-28): the user picked it to run while they paint maps in the editor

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
