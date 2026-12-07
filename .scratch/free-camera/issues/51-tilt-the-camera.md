# 51: Tilt the camera between the Default View and the Bird's-eye View

**What to build:** At any Quarter Angle, the player can hold the camera at any tilt between the Default View's (30°) and the Bird's-eye View's (about 84°), so a turned view isn't hidden by the map's back walls.

Chosen by the user, 2026-12-07, from ticket 49's proposal: "build the tilt as you recommend".

**Blocked by:** none

**Status:** wontfix (2026-12-07), removed by the user: the camera question is bigger than a tilt and goes to a grilling session first

## Why

Ticket 49 measured all 266 battle maps: the Default View hides 11% of the tops units stand on; turned views hide 41% on average (worst angle 56%). Tilted to 70°, a turned view hides 11%, as at the Default View. The game rebuilds its sprite billboards from the view's tilt every frame (`0x28b96a`–`0x28b9e8`), so sprites should need no work. Read ticket 49's findings first.

## Controls (the dispatcher's recommendation, accepted by the user)

- **Controller, Camera Mode (hold L2):** right stick up/down tilts the camera, held smoothly (not in steps). The game's zoom, today on right stick up/down, moves to the D-pad up/down while L2 is held. Left/right stay Quarter Turns; L3 stays Reset Camera.
- **Keyboard and mouse:** hold Tab and move the mouse up/down to tilt; the wheel still zooms. R / T stay Quarter Turns.
- **Reset Camera** (L3 / F, and a Battle's start) also puts the tilt back to the Default View's.
- Settings: an invert option for the tilt on stick and mouse, and a tilt speed, in `tor-free-camera.ini`, documented in `docs/mod.md`.

## Acceptance

- [ ] The tilt holds at any value between 30° and the Bird's-eye View's, at every Quarter Angle, until changed or reset
- [ ] Units, map objects, the cursor hand, the AT label and the cursor stay upright and on their cells at every tilt (screenshots at 30°, 50°, 70°, max, at each Quarter Angle)
- [ ] Cursor following (`keep_view.c`), the ground pivot (`ground.c`), the pan limits (ticket 47) and the Bird's-eye View after a pan (ticket 43) still work when tilted; written in the ticket how each was checked
- [ ] At the default tilt nothing changes: the Default View at 0° is pixel-identical to today's (save for animation)
- [ ] The game's own Preset View steps (Camera: Rotate Left/Right) still work, and what a Preset View step does with a held tilt is decided and written down (the agent decides; simplest that doesn't fight the player)
- [ ] The controls above work on the controller and on keyboard and mouse; `docs/mod.md`, `GLOSSARY.md` and an ADR record them (ADR 0005's "Consequences" updated)
- [ ] An in-game preview page: Almorica at 180° at 30° and at 70°, and the checks above

## Comments

- 2026-12-07, the user (relayed to the agent): "you can take it as a given that it will always be good in the default 0-degree angle that's isometric. Therefore, there is never any point to check that, only for the 3 other angles that are isometric." Checks and pictures cover 90°, 180°, 270° only; 0° is not checked or shown.
- 2026-12-07, the user: "Tell that agent to stop. We completely remove the ticket. I feel like this is so complicated that we need to run the matchbook skills to have a breakdown interview style, because there's more to it. There's also the aspect of the fixed 4 angles, but we know that we can free-forward move the camera, right? Confirm that first, because if that's the case, we also need to find a way to rotate the camera freely and have some sort of window that sees through the walls."
  The agent was stopped mid-build. Its uncommitted mod/src changes are kept, unapplied, in `analysis/ticket51/abandoned.patch` (not tracked); the tree was restored to HEAD. Saves checked unchanged against `analysis/ticket51/saves-before.sha256`; the DLL and edits folder were taken out of the game folder.
