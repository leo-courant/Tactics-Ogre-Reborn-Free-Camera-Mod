# 65: A slight tilt, from 30° to 45°

**What to build:** At any turn, the player can raise the camera a little, from the Default View's 30° up to 45°, to peek past a wall or a terrace. It stays where they leave it, and Reset Camera puts it back.

Decided by the user, 2026-12-07, in ticket 57's interview (Q2, Q8, Q9). The user wants "a slight camera tilt to its fixed isometric position, for example to peek around a corner", not ticket 51's full range up to the Bird's-eye View.

**Blocked by:** 64 (the same input code).

**Status:** ready-for-agent (2026-12-07)

## Controls

- **Controller, Camera Mode:** right stick up/down tilts, smoothly. The game's zoom (three steps, unchanged) moves to the D-pad up/down while Camera Mode is held.
- **Keyboard and mouse:** Tab held + mouse up/down tilts. The wheel still zooms.
- **Reset Camera** (L3 / F, and a Battle's start) also puts the tilt back to 30°.
- **Settings:** tilt speed, and invert tilt on stick and mouse.

## Where to start

- Ticket 51's stopped attempt (30° to 84°) is kept unapplied in `analysis/ticket51/abandoned.patch`, with its in-game probes in `analysis/ticket51/checks.log`. Reuse what helps.
- Ticket 49 (Direction 2) explains why sprites need no work: the game rebuilds its billboards from the view's tilt every frame. Its numbers: a turned view hides 41% of the standable tops at 30° and 28% at 45°.

## Acceptance

- [ ] The tilt holds at any value from 30° to 45°, at any turn, until changed or reset.
- [ ] At 45°, at 90°, 180°, 270° and one diagonal:
  - units, map objects, the cursor hand and the AT label stand upright on their cells;
  - cursor following, the ground pivot, the pan limits and the Bird's-eye View after a pan still work.
  The ticket records how each was checked.
- [ ] At 30° nothing changes from ticket 64's result.
- [ ] The game's own Preset View steps (Camera: Rotate Left/Right) still work. What a step does with a held tilt is decided (the simplest thing that doesn't fight the player) and written down.
- [ ] `docs/mod.md`, `GLOSSARY.md` and `mod/dist/README.txt` cover the tilt.
- [ ] A plain preview page: Almorica 180° and `bg019_04` 180° at 30° and at 45°, with a short clip of the tilt.

## Comments
