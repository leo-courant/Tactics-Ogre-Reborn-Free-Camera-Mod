# 49: Turned views are blocked by the map's back walls: brainstorm what to do

**What to build:** A brainstorm with previews, ending in one recommendation: how a turned view (90°, 180°, 270°) can show the play area as well as the game's own views do, when the map was designed to be seen only from the front.

Asked by the user, 2026-12-07: "Some of the maps, or a large majority, are designed to only work in those two camera angles that are default, the bird's eye view one and the default isometric. The problem is if we default to the 90-degree angles, 0, 90, 270, 180, then the issue is that we're always turning the camera in the non-default isometric angles to angles that are just completely blocked by the back wall. Like a cube where you only keep 3 connecting faces. Add a ticket to brainstorm this, whether we want to make some walls, these exterior ones, transparent when we rotate the camera to these angles, or if we want to opt with a way to make the sprites work while going at atypical angles that they're not originally drawn to be for. For example, when we freehold the camera at a degree that's between the default isometric and the bird's eye view. Perhaps by putting those sprites over 3D models themselves, or finding some other cheats to make this work."

**Blocked by:** none. Previews first, the user decides.

**Status:** in progress (2026-12-07)

## The problem as the dispatcher reads it

- The game's maps are built to be seen from one side: the default isometric view (Yaw 0°) and the Bird's-eye View. Tall walls stand along the back edges, where they frame the map without hiding it.
- Turned by a Quarter Turn, those back walls come to the front and hide the play area: like a cube that keeps only three faces, now seen from the side of the faces it keeps. Hidden Sides (ADR 0003, tickets 29, 34) closes the open sides, which makes the map whole but can make this worse.
- The camera only turns in Quarter Turns (ADR 0005) because unit sprites are drawn for four facings only; free angles were dropped for that reason.

## Directions to weigh (the user's, and any better ones found)

1. **See-through walls on turned views:** fade, cut away or hide the walls that stand between the camera and the play area when turned (the outer walls, or anything above a height in front of the cursor or the acting unit). Which walls, how decided per map without per-map work (see memory: no manual per-map steps), how it looks.
2. **Sprites that work at other angles:** let the camera rest at angles the sprites weren't drawn for, e.g. a pitch between the default isometric and the Bird's-eye View, or a Yaw between Quarter Angles. Ideas: put sprites on 3D stand-ins, billboarding tricks, picking the nearest drawn facing, other cheats. What it would take, and how it would look.
3. ~~Anything else~~ dropped by the user (see Comments): only directions 1 and 2. Within direction 2, any easier way to make the sprites work at any angle counts.

## Acceptance

- [ ] Each direction written up in this ticket: what it is, how it would be built in this mod (with the game's code and data it depends on, from the docs and the code), cost, risks, and what it looks like
- [ ] Measured, not guessed: on a set of maps (ground and floating, include Almorica), how much of the play area (top faces where units can stand) is hidden at each Quarter Angle today, against 0°
- [ ] Offline previews (the editor's renderer or ticket 34's pipeline) of the leading directions on a few maps, at the turned angles; plain page, statement at the top of what is tested
- [ ] One recommendation, and the question for the user, at the end
- [ ] Nothing built into `mod/src/`; no game run (other tickets hold the game)

## Comments

- 2026-12-07, the user, on the dispatcher's summary ("anything cheaper it finds, such as a steeper camera when turned"): "By anything cheaper it finds, I mean an easier way to get the sprites to work at any angle. I do not want to consider any other alternative than these two options." Only direction 1 (see-through walls) and direction 2 (sprites at any angle, including easier tricks for it) are in scope.
