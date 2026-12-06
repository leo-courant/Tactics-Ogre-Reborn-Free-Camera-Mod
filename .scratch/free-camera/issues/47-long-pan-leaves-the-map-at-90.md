# 47: A long pan on a turned view takes the middle of the screen off the map

**What to build:** However long the left stick is held on a turned view, the middle of the screen stays over the map, as the game keeps it in the stock view.

Found by the agent on ticket 43 (2026-12-06), in passing.

**Blocked by:** none

**Status:** ready-for-agent (triaged by the user, 2026-12-06: "do your recommendation")

## What happens

- Almorica, save 001, view turned to 90°: holding the left stick up for 2.5 s moves the turned view's middle off the map. Picture: `analysis/harness/t43c-090-up-2500-2panned.png`.
- The same in the build before ticket 43's fix, so that fix neither caused nor cured it. Not looked into.
- Ticket 37 noted something like it at 180° ("After 0.9 s the turned view itself shows no map ... The stop is the game's own (ticket 22)"). So the game's own stop for the pan may be measured on the unturned view, as ticket 43 found for the view step's check.

## To find out first

- Where the game stops a pan in the stock view, and what that stop measures.
- The other angles and directions.

## Acceptance (draft)

- [ ] At 90°, 180° and 270°, a 2.5 s pan in each direction leaves map under the middle of the screen
- [ ] Nothing changes at Yaw Offset 0
