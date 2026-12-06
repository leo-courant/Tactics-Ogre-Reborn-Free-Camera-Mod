# 43: The Bird's-eye View shows only the backdrop after a pan to the map's edge at 90°

**What to build:** A view step into a Bird's-eye View from a turned, panned view lands over the map.

Found by the agent on ticket 18 (2026-12-06), in passing; not caused by that ticket.

**Blocked by:** none

**Status:** in progress (2026-12-06)

## What happens

- Almorica, save 001, Denam's turn, view turned to 90°. After panning with the left stick to the map's edge by the gate, the step into the Bird's-eye View showed only the backdrop: `analysis/harness/t18c-bird.png`.
- The mod's log at that moment has `ground: the game moved a turned camera ... pivot back to the target` (ticket 37's option 1 letting go of the ground point): `analysis/ticket18/run1-mod.log`.
- Without a pan, the Bird's-eye step and back at 90° is fine (ticket 18's and ticket 37's checks).
- Ticket 37 noted "Bird's-eye targets off the map" on the build before it too, and filed them under ticket 22. So this may be older than today's work. Not compared against an older build.

## To find out first

- Whether the build before ticket 37 (1aef101) does the same from the same spot.
- How far the pan has to go: any pan, or only one that reaches the map's edge.
- The other angles (180°, 270°).

## Acceptance (draft)

- [ ] At 90°, 180° and 270°, after a pan to each edge of the map, the step into a Bird's-eye View shows the map, and the step back returns to the view left
- [ ] Nothing changes at Yaw Offset 0

## Comments

- 2026-12-06, the user, triage, on the dispatcher's recommendation of ready-for-agent: "ok go with your recommebdation".
