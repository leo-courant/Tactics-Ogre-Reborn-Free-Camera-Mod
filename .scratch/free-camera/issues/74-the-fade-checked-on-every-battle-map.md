# 74: The fade, checked on every battle map

**What to build:** The fade rule (ticket 67, picks in ticket 69) already runs on every map, with nothing set per map. Until now it has only been checked on six scenes and the 28 maps of ticket 71. This ticket checks it on every battle map, finds the maps where it does something wrong, and turns each kind of fault into a fix of the rule (not a per-map exception) or a ticket.

Asked by the user, 2026-12-08: "your tests are running on these few selected maps, which is a good selection, but we will also later have to figure out how to apply this logic to every single map."

**Blocked by:** none for the offline sweep (offline lane). Its in-game spot checks wait for 73.

**Status:** in progress (2026-12-08)

## What to do

1. **Offline, every battle map:** all 266 distinct geometries of ticket 49 (its list), at 45°, 90°, 135°, 180°, 225°, 270° and 315°. Use the mod's own piece code (`mod/src/fade.c`, built for the host) where possible, so the sweep tests what ships, and draw with the depth test (ticket 73's fix). For each map, measure:
   - how much of the play area the fade uncovers (ticket 49's measure, with units on every standable cell);
   - what is still hidden after the fade;
   - how many pieces there are, how big, and what share of the map fades;
   - the time the per-frame decision would take, against the frame budget.
2. **Flag what looks wrong,** by rules decided up front, for example:
   - a piece covering a large share of the map;
   - a fading piece whose top is mostly standable ground;
   - a cell still hidden behind a piece that doesn't fade;
   - a fade that changes a lot between neighbouring angles (flicker);
   - over the frame budget.
3. **Group the flagged maps by kind of fault,** with one picture per kind (the user's rule: only what matters, about 8 pictures at most, everything else as numbers).
4. **For each kind,** propose one fix of the rule, checked on the whole set, or write a ticket for it. No per-map exceptions, no manual steps per map.
5. **After 73:** in-game spot checks on 3 to 5 of the worst flagged maps.

## Acceptance

- [ ] A table over every battle map, in the ticket's work folder, summarised in the ticket: uncovered share, still hidden, pieces, frame time.
- [ ] Faults grouped by kind, each with one picture, a proposed rule fix or a ticket number.
- [ ] A short preview page for the user.
- [ ] Nothing per map. `mod/edits/` untouched.

## Comments
