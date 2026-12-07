# 57: The free camera: break it down in a grilling session

**What to do:** Run the `grilling` skill with the user, in its own session with a fresh context, on the camera question that replaces ticket 51 (the tilt, removed). The session ends with a shared understanding the user confirms. That understanding is then written down as new tickets (and an ADR if it reverses ADR 0005). Nothing is built in that session.

Asked by the user, 2026-12-07: "We completely remove the ticket. I feel like this is so complicated that we need to run the matchbook skills to have a breakdown interview style, because there's more to it. There's also the aspect of the fixed 4 angles, but we know that we can free-forward move the camera, right? Confirm that first, because if that's the case, we also need to find a way to rotate the camera freely and have some sort of window that sees through the walls." Then: "No in a separate session, with a fresh context window."

**Blocked by:** nothing

**Status:** done (2026-12-07), the user confirmed the shared understanding; tickets 64–67 and ADR 0007

## What is already known (start here)

- **Free turning is possible.** The mod had a Free Turn (any Yaw Offset, continuously). The user removed it on 2026-12-06 (ticket 38, [ADR 0005](../../../docs/adr/0005-quarter-turns-only.md)) because a unit's sprite has only four facings, so between Quarter Angles every unit faces slightly wrong. The code for in-between angles still runs during the 0.3 s Quarter Turn, and analysis tools can still set any angle through the `TORFC-YAW-OFFST` marker (`mod/src/yaw.c`).
- **Tilt needs no sprite work.** The game rebuilds sprite billboards from the view's tilt every frame (ticket 49, Direction 2). At a 70° tilt the turned views hide 10.9% of standable tops, against 11.1% for the Default View and 40.8% for today's turned views.
- **See-through walls** were costed in ticket 49 (Direction 1): a whole-map cutaway or lattice per angle, large cost; whether the map draw can blend is unknown without the game. A cursor-local window was named but not measured.
- **The user's scope from 49:** only two directions: walls made see-through, or sprites made to work at any angle (including easier tricks for them, e.g. 3D models under the sprites).
- **Ticket 51's stopped attempt** (tilt, controls: Camera Mode right stick up/down tilts, zoom to D-pad) is kept unapplied in `analysis/ticket51/abandoned.patch`.
- **Fact report** for the interview (can the map draw fade; does Hidden Sides hold up at 45°/135°/225°/315°; what bringing back the Free Turn costs): `analysis/camera-grill/facts.md`, written by an offline agent on 2026-12-07. If the file is not there yet, the agent is still running.
- Read also: ticket 49 (Findings), `GLOSSARY.md`, ADRs 0002, 0004, 0005.

## The user's standing rules that bear on it

- The 0° view never needs checking; pictures and checks cover 90°, 180°, 270° (and now any free angle).
- One proposal, self-checked; no option menus in the end result (the grilling's questions with a recommended answer are fine).
- Big, separate problems become their own tickets.

## Starting prompt for the new session

> /grilling The free camera, ticket 57: `.scratch/free-camera/issues/57-free-camera-grilling.md`. Read it whole first, then interview me.

## Comments

- 2026-12-07, interview held. The user's summary: "you could summarize this entire ticket as just do exactly what triangle strategy does." Where Tactics Ogre can't copy it exactly, take the closest equivalent: "We don't want to over-engineer if there is a really good solution that's easily or easier to attain."
  - **Research:** Triangle Strategy turns freely, with a 90° flick and continuous zoom, and its characters have 8 facings. No source confirms a tilt or describes how it handles walls (`analysis/camera-grill/triangle-strategy-camera.md`, summarised in ADR 0007).
  - **Preview the user saw:** units at in-between angles in the Free Turn era, https://claude.ai/artifact/8FJ4HYAJQycjNakaM6ZGeo (source `analysis/camera-grill/page/`).
  - **Settled:**
    - Free turning comes back, units showing their nearest facing (ticket 64, ADR 0007 supersedes 0005).
    - A slight tilt from 30° to 45°, stick up/down, with zoom moved to the D-pad (ticket 65).
    - A game probe of whether the map can blend (ticket 66).
    - A see-through window that follows the cursor: a fade if the game can blend, else a screen-door, a clean hole last. It works on whatever the map draws, at every angle; no outlines; no Direct3D 11 hook (ticket 67).
    - Checks now cover the diagonals as well as 90/180/270.
  - The user: "yes to all … I'm going to need a preview of some of this before I'm able to confidently answer more … just go ahead and implement … Go with your recommendation."
