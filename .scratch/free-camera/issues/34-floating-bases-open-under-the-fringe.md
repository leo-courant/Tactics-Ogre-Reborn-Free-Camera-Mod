# 34: Floating maps are open under their front fringe when turned

**What to build:** Seen turned, a floating map's base has no slots to the sky.

Found by the user on 2026-11-29 in the editor, marked with holes:
- `bg111_05_c0_t00`: "missing sides in the elongated areas on the side at the base all around"
- `bg111_07_c0_t00`: "sides of map"
- `bg111_10_c0_t00`: "sides have holes in them, at the base"
- `bg022_01_c0_t00`: "sides of pillars"

**Blocked by:** none Previews first, the user decides.

**Status:** in progress (2026-12-06, round 4 of the previews)

## What was found

- These maps float. The game's own +x and +z sides end in a ragged rock fringe (stalactites), at different depths per column, well above the mesh's lowest point (`bg111_10`: −0.7 to −2.0; `bg111_07` goes to −3.7).
- Since ticket 29 every new −x and −z wall goes down to the lowest point.
- Turned (Yaw 45, 315), you see a stock +x side and a new −z wall together. Under the stock side's fringe there's nothing until the new wall's back, which the game culls: slots of sky between thin columns. Offline, most of these maps' see-through area is at Yaw 0, 45 and 315 for this reason.

## What the user wants (2026-11-29)

- No block and no stilts: "we don't want these massive stilts to add a giant base under the map". The map "is supposed to rise, like a floating island"; closing it down to the lowest point "is like turning a slim and slick body into a cube".
- "Before we resort to that method, we should be able to do better."
- Not decided yet. Investigate properly when this ticket is picked up; nothing below is built into the mod.

## Prototypes shown (offline, scratch copies only)

Page with the pictures: https://claude.ai/artifact/7v3q9DPuscJm2hA8iqcfdW

1. **Close the fronts too, down to the lowest point.** Turned down: it raises the map on a block.
2. **The same, drawn only when turned.** Same block when turned.
3. **Back walls end where the face across ends.** Some columns still hang lower than others.
4. **Close to one base depth per map** (the median bottom of the fringe). Not answered; still adds a base.
5. **Walls end at the island's own underside.** The fringe's depth at each edge cell (lowest +x/+z face whose foot stands on nothing), spread over the map along +x and +z, smoothed, and kept a step below each cell's top; every new piece below its cell's underside is dropped. Nothing is added to the front, so Yaw 0 stays stock.
   - See-through samples, today → option 5: `bg022_01` 19,816 → 235; `bg111_07` 13,843 → 3,349; `bg111_05` 14,449 → 3,834; `bg111_10` 16,952 → 14,271 (its terraces float above each other).
   - Flaws seen: a stray strip behind `bg111_07` (a cell with no estimate); the lowest row doesn't use the stalactite tiles.

## To investigate

- Whether option 5's underside is the right model, and how to estimate it under cells far from any fringe.
- How to tell a floating map from a ground map, so ground maps keep ticket 29's closed backs.
- The bottom row's tiles (the fringe's stalactites) and what the underside itself shows from low angles.
- `bg111_10`: which of the remaining see-through is the map's own design.

## Round 2 (2026-12-06): one rule, two proposals A and B

Page with the pictures: https://claude.ai/artifact/MyvTqRqHDFGRaPWmWC3VAg

Nothing is in the mod. The prototype is a private copy of the generator, `analysis/ticket34/src/hidden_sides.c` (ignored by git, like all of `analysis/`); `mod/src/` is untouched. Views are the Quarter Turns 90, 180, 270 (ADR 0005), so the holes show there, not at 45 and 315.

### The rule

1. **Floating test, once per map.** For each whole s along x and along z, the outermost +x (+z) stock side and its foot. If more than half of these edge columns end more than one step above the mesh's lowest point, the map floats. Otherwise nothing below runs and the output is byte for byte today's. Census over the 398 dumped map files: floating maps score 0.53 to 1.00; the highest ground map is `bg014_06` at 0.38.
2. **Underside per cell** (option 5's model, kept). A stock side triangle is fringe when no face of the same plane continues below its foot and its foot stands on nothing (no top in front, or a top below the foot). Its foot gives its cell's own depth. Cells are walked from front to back: a cell with its own fringe takes that depth; a cell without one takes the shallower of its +x and +z neighbours' depths (deeper, it would show as a block under the front). Cells with no estimate take the lowest point. Kept at least a step below the cell's top (a "capped" cell).
3. **New walls end at the underside.** Pieces below it are dropped; a wall that now ends in the air gets the nearest stock fringe tile (stalactites) on its lowest row. Under a cell whose neighbour hangs deeper, a short underside wall is added from the cell's depth down to the neighbour's.
4. **A against B** (env `T34=160` in the prototype). B also counts a side whose top in front is higher than the side as not fringe, and carries the depth across holes in the map to the next cell with one. B is shallower and more solid where the island is one body; A copes better with gaps and towers.

### What the page shows, per map

- `bg111_05`: both lift the block. A is better: B opens a hole through the middle at 180 and goes deeper at the front right. At 90 and 270, both show sky through the middle where the map has no floor (today's deep walls hid it).
- `bg111_07`: the pillars are gone in both. B is better at 180 (A leaves two legs with sky between them). At 270, A has two thin legs, B one deeper solid wall. The waterfall is stock and stays.
- `bg111_10`: B is better at 180 (A keeps deep curtains with slots of sky). At 90, A keeps curtains with a tall slot, while B is slim but leaves a pale hanging sheet and hairline slivers by the waterfall. 270 barely changes.
- `bg022_01`: B is better: solid, where A leaves small slits and holes under the platform's edge (enclosed sky at 180: A 7,347 px, B 946).
- The other 13 maps the rule changes (180° pictures on the page): `bg021_05_c3`, `bg111_01`–`04`, `06`, `08`, `09`, `11`, `12` all float and lose their block in both. B leaves thin stilts to the bottom on `bg111_08` and `bg111_12`. `bg111_13` (marked done by the user) changes a little (3.7%). `bg112_01` gets worse in both: a room sunk in a black plane, not an island, but the test takes it for floating; yellow gaps open under the room's walls. `bg206_01` is a story room (ticket 40), so it has no effect in the game.

### What still looks wrong (on the page too)

- Neither proposal wins on every map; see above.
- Legs and sheets remain wherever the stock fringe itself hangs deep (waterfalls, deep pillars).
- Small yellow triangles at the towers' rounded corners: off-axis chamfers the generator never closes, which today's deep walls hid.
- Some floors are only one step thick (capped cells: up to 7 per island; `bg112_01` 40 in A, 35 in B).
- `bg112_01` is worse; a better floating test is not found yet.
- The underside itself isn't drawn; from the game's camera you never look up at it.

### On the "To investigate" list

- **The underside model:** option 5's model works once the fringe is read per face (a face counts only if nothing of its plane continues below it) and the depth is carried front to back. Cells far from any fringe take their front neighbours' depth (A), or the next depth across holes (B). Tried and dropped: taking the deeper of the neighbours (the "deep" variant): on `bg111_07` a waterfall that reaches the lowest point carries its depth to everything behind it, and the block comes back.
- **Floating against ground maps:** the edge-column test above. With it, 381 of 398 map files are byte-identical to today in A and in B, and the same 17 change.
- **The bottom row's tiles:** done in both proposals: the lowest row of a wall that ends in the air takes the nearest stock fringe tile.
- **`bg111_10`'s own see-through:** its terraces float above each other by design. The stock front view (0°, nothing new drawn) has 11,073 px of enclosed sky, and at 270 there is about as much today as in A and in B (15.5k–16.2k). The new walls don't add it.

### Checks

- Census, `analysis/ticket34/tools/census.sh` (today's generator against the prototype on all 398 files in `analysis/hstest/all/`): 381 identical, 17 changed, the same 17 in A (`census/diff-A.txt`) and B (`census/diff-B.txt`).
- Front: every changed map rendered at 0°, 0 pixels changed in A and in B.
- No painted map is touched: none of the 17 has painted tiles in `mod/edits/`, and nothing under `mod/edits/` was written.
- Built with `-Wall -Wextra -Werror`; run under the address and undefined-behaviour sanitizers on all 398 files, and on the 17 changed maps in A and B (same output as the plain build): no error.
- Not tried in the game; the game was not run.

### Pictures

- Page and pictures: `analysis/ticket34/page/index.html`, `analysis/ticket34/page/img/MAP-YAW-{today,A,B}.jpg`, `-changed-{A,B}.jpg`, `-close-{today,A,B}.jpg`; numbers in `page/img/stats.txt`. Made by `tools/page.py` and `tools/mkpage.py`.
- Earlier round-2 pictures of A alone: `analysis/ticket34/pics/`.

### The question for the user

Which proposal goes into the mod: A, B, or neither (and what still looks wrong)? And is it all right that `bg112_01` gets worse until a better test is found, and that `bg111_13`, marked done, changes?

## Round 3 (2026-12-06): one proposal, closed bodies

Page with the pictures: https://claude.ai/artifact/LMpao6yNqrDLLSMmQbx5MH

Nothing is in the mod and the game was not run. The prototype is `analysis/ticket34/src/hidden_sides.r3.c` (env `T34=10240`), a private copy like round 2's; `mod/src/` is untouched.

### What was found

- **The screenshot** is round 2's close-up of `bg111_10` at 90° (window 720,540 to 1680,1080 of the full view).
- **The white band** in its "today" picture is not in the picture file (no white rows). It is the browser drawing a picture that had not finished loading. The round 3 pages use progressive pictures on a grey placeholder.
- **Round 2's pictures did not cut out transparent texels.** The stalactite tiles are transparent between the points (alpha 0 over a dark matte). The game draws them cut out, and round 2's renders drew them as dark solid strips. All round 3 pictures cut them out (render `ALPHA=1`). With that, today's deep walls are a lattice of holes: they are built of stalactite tiles from top to bottom.
- **Why round 2 had sheets:** the mod adds only −x and −z faces. A block's other sides (+x, +z) can only be the game's own. Any new wall that goes lower than the game's side beside it has nothing closing it, so it hangs as a flat sheet from some angle.

### The rule (one rule, no per-map tuning)

1. **Floating test:** as in round 2, but only edge columns whose outermost game side is at the map's real edge count (within half a cell of the outermost top in that row). `bg112_01` (a room in a black plane) scores 0.00, so it stays byte for byte as today. Floating maps score 0.53 to 1.00; the highest ground map is 0.16 (`bg014_0D_c3`).
2. **Bodies:** a cell whose game sides hang on nothing reaches their lowest foot. Other cells take the island's thickness from the cells in front (+x, +z), capped at the map's median fringe thickness, so a deep cliff or waterfall doesn't drag everything behind it down.
3. **Closed bodies:** a cell goes no lower than the game's own side at its front edge (+x, +z). That side closes the block, so every new wall ends where the game's rock beside it ends, and nothing new hangs as a sheet. The game's side is scanned through windows of any size.
4. **Solid tiles mid-wall:** the stalactite tiles (cut out, up to 3 rows above an open foot) are used only on a wall's lowest row. Higher rows take the first solid tile above them in the same texture column.
- **Tried and dropped:**
  - Round 2 B's carry across holes with the new tiles: sheets stay where the depth crosses a gap.
  - The thickness carry without closed bodies: flaps under every deep cliff.
  - Keeping only the sides seen from the camera's foot: it dropped bodies that are needed.
  - Closed bodies that stop at the first window in the game's side: it lifted the cliff under `bg111_10`'s walkway and opened a slot.

### What it does

- **`bg111_10` 90° (the screenshot):** the curtains and flaps are gone. New walls meet the game's rock at corners. Enclosed sky: 37,844 px today, 7,520 now. Mid-wall cut-out pixels: 142,447 today, 365 now.
- **`bg111_05`:** the hole through the middle at 180° is closed (27,332 → 3,832). At 90° there is more sky than today (19k → 40k): the map is separate blocks with no floor between them, which today's deep walls hid.
- **`bg111_07`:** solid. The pillars are gone.
- **`bg022_01`:** solid, where today is a lattice of holes.
- **`bg112_01`:** identical to today.
- **The 12 other floating maps** lose their block and their cut-out lattice.
- **`bg111_06`:** the user has since noted "holes on sides" on it in the editor; it is now solid.

### Faults left (all on the page, section 5)

- **The game's own narrow legs.** Some of the game's own sides hang deep as one narrow face, and today's deep walls hid them. Now they hang alone:
  - Worst: `bg111_03` at 270° (a row of legs).
  - Also `bg111_01` 270°, `bg111_06` and `bg111_12` 180°, `bg111_11` 270°.
  - A new back wall would make a pillar at 180°/270° but a flap at 90°. Closing them needs faces toward the 0° front placed where 0° can't see them: a new kind of face for the generator and the editor.
- **Other stock pieces now visible:**
  - `bg111_10` 90°: a 1/16-cell hairline left of the waterfall; pale cliff faces at the right end with a small wedge of sky (also there today).
  - `bg111_07`: the waterfall at 90°; a thin dark stand at 270°; teal flecks at 180°/270°.
- **New slivers:**
  - `bg111_10` 270°: hairline slits where new walls step back; loose rock points under the walkway.
  - `bg111_05` 270°: one small pillar with a thin sliver.
  - `bg022_01` 180°: one pillar split by a slit of sky.
- **Deep keel:** `bg111_10` 180° keeps a deep closed body where the game's cliff goes to about −5.
- **Half-transparent tiles higher up:** they stay on some maps (`bg111_01`, `bg111_08`, `bg111_11` at 180°). Today's walls have more of them. This needs its own ticket, because it changes every wall's tiles, on ground maps too.
- **`bg206_01`** (story room, no effect in the game) becomes an open frame at 180°.

### Checks

- Census (`tools/census-r3.sh`, today against round 3 on all 398 files): 382 identical, 16 changed (round 2's 17 minus `bg112_01`). List: `census/diff-r3.txt`; scores: `census/edges-r3.txt`.
- Front: all 16 rendered at 0°, 0 pixels changed (asserted by `tools/r3mkpage.py`).
- Built with `-Wall -Wextra -Werror`. Run under the address and undefined-behaviour sanitizers on all 398 files: no error, same output as the plain build.
- `mod/edits/`: none of the 16 has painted tiles (six carry only the user's notes). Nothing there was written.

### Pictures

- Page: `analysis/ticket34/r3/page/index.html`.
- Pictures: `r3/page/img/MAP-YAW-{today,now}.jpg`, close-ups `MAP-YAW-close-{today,now}.jpg`, the screenshot's spot `spot-{today,A,B,now}.jpg`.
- Numbers: `r3/page/img/stats.txt`.
- Made by `tools/r3page.py` and `tools/r3mkpage.py` (hand-written parts in `r3/page/notes.html`).
- Review crops: `r3/look/`.

### The question for the user

1. Does round 3 go into the mod as shown?
2. Are the faults left acceptable for now? Above all, the game's own narrow legs (`bg111_03` at 270°), plus the few slivers and the deep keel under `bg111_10`. Or should the legs be closed first, with hidden front-facing faces (another round)?
3. Should the half-transparent tiles higher up the walls get their own ticket?

## Comments

- 2026-12-06, the user, triage, after the dispatcher explained ticket 34 and recommended ready-for-agent for 34 and 18: "ok do that for those then". Ready for an agent, previews first: nothing goes into the mod before the user has judged the previews.
- 2026-12-06, agent: round 2 built as previews only (two proposals A and B, one rule for all maps, ground maps byte-identical). Page: https://claude.ai/artifact/MyvTqRqHDFGRaPWmWC3VAg. Waiting for the user to choose A, B or neither.

- 2026-12-06, the user, on the round 2 preview, with a screenshot of one of its close-ups (today, proposal A, proposal B; kept as `analysis/ticket34/user-2026-12-06-bare-faces.png`): "furthermore none of the 2 proposals are without fault: (image). they both show 2d faces that are bare".
  - Before that the user asked "do you recommend a or b"; the dispatcher recommended B, on condition that the hole through the middle of `bg111_05` at 180° is closed and `bg112_01` stays as it is today. The user has not chosen between A and B.
  - Dispatcher's reading of the screenshot: in both proposals the new walls hang under the island as flat sheets with nothing behind or under them (in A long curtains, in B shorter flaps and one hairline sliver), so from the turned view they read as paper, not rock. The round 2 notes already say "the underside itself is not drawn". The "today" picture in that close-up also has a white band along its bottom, which looks like a fault of the picture.
- 2026-12-06, agent: round 3 built as previews only (one proposal: closed bodies, solid mid-wall tiles, a floating test that leaves bg112_01 as today). Page: https://claude.ai/artifact/LMpao6yNqrDLLSMmQbx5MH. Waiting for the user's decision; the faults left are listed in "Round 3".

- 2026-12-06, the user, on round 3: the dispatcher looked at `spot-now.jpg`, `bg111_10` at 90° and `bg111_03` at 270°, said bare flat pieces remain (a row of thin legs and pale sheets under `bg111_03` at 270°, a leg and pale faces on `bg111_10` at 90°), and recommended another round that closes the game's own narrow legs with hidden front-facing faces before anything goes into the mod, and a separate needs-triage ticket for the half-transparent tiles higher up the walls. The user: "go with your recommendation". The tiles are ticket 46.
