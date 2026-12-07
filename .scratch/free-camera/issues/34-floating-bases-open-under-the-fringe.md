# 34: Floating maps are open under their front fringe when turned

**What to build:** Seen turned, a floating map's base has no slots to the sky.

Found by the user on 2026-11-29 in the editor, marked with holes:
- `bg111_05_c0_t00`: "missing sides in the elongated areas on the side at the base all around"
- `bg111_07_c0_t00`: "sides of map"
- `bg111_10_c0_t00`: "sides have holes in them, at the base"
- `bg022_01_c0_t00`: "sides of pillars"

**Blocked by:** none (previews done: round 8 accepted)

**Status:** done (2026-12-07), accepted by the user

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

## Round 4 (2026-12-06): blocks closed by front faces

Previews only. Built offline in a private copy of the generator (`analysis/ticket34/r4/src/hidden_sides.c`, from round 3's); `mod/src/` was not touched, nothing under `mod/edits/` was written, the game was not run. Page: https://claude.ai/artifact/14RUnFqE3DUyw6zsNHes3C (local copy `analysis/ticket34/r4/page/index.html`).

### What was found

- Why rounds 2 and 3 always left a sheet: the game draws only the front faces of its model, and the mod could add only -x/-z faces. So a block's +x/+z side could never be closed below the game's own side, and the game's narrow legs (+x/+z faces) could never get a side of their own on that edge.
- The fix is the user's idea ("supplant blocks underneath"): each cell is one block from its top down to the island's underside (round 3's bottoms), closed on all four sides. For that the generator gets a new kind of face pointing +x/+z (a **front face**), standing in the plane of the game's side below its foot.
- A front face is seen by the stock camera at Yaw Offset 0 unless the map in front hides it. Two versions are shown: **A, 0° kept** (the proposal): a front face is built only where a hidden test proves the stock camera can't see it, else the block is shortened there as in round 3; **B, 0° changed**: every block closed all the way down.

### The rule (one rule, no per-map tuning)

1. Blocks and bottoms as in round 3 (floating test; ground maps and `bg112_01` untouched).
2. The game's side is read as a foot outline at 9 points across the cell edge (bisected to 1e-3), so diagonal feet are followed exactly.
3. Front face from the outline down to the block's underside, in quarter-step bands; a band is kept only if every ray towards the 0° camera (33 across the edge with a 0.03 margin, every twelfth of a step) hits a stock triangle facing that camera at a texel opaque within one texel all round. A failed band raises the bottom (to a whole step; never a strip under half a step). Pointed feet that reach the underside are left open (filled, they hung as lone flags).
4. Backing 0.01 inside the block behind the game's lowest cut-out rows, where hidden, so the rock points now mid-wall don't show sky.
5. Texture: always rock, from the nearest fringe column (its lowest tile on the lowest row, its first solid tile above), not mirrored; light as the other new faces.
6. The test needs the map texture's alpha: with round 3's guess of the cut-out tiles, 60 px changed at 0° on `bg111_03`. In the prototype the alpha comes from the dumped atlas (`T34_ALPHA`).
- Mode bits in the prototype: 16384 = front faces, 32768 = no hidden test (B). A runs as T34=26624, B as T34=59392.

### What it does

- **`bg111_03` at 270°:** the row of legs become square pillars (the -x side as before, plus the new front face on +x, hidden from 0°). The deepest leg is a pillar only for its upper two thirds; its lowest part is still a sheet (the block had to stop short to stay hidden). A thinner dark sheet stays at the far left. The price: the pillars now also show at 180° (where the game's legs are culled), hanging deep under the island; they read as stilts there.
- **The user's spot (`bg111_10` at 90°):** the pale cliff sheets on the right are now one closed block (its left side is a new +x face, hidden from 0° by the map in front). Enclosed sky in the full 90° view: today 37,844 px, round 3 7,520, now 264. Still there: the 1/16-cell hairline, the waterfall (the game's), a grey tooth and a short dark tab of the game's fringe. The narrow pillar on the left is unchanged since round 3.
- **Version B** changes the 0° view on 15 of the 16 maps (8,100 to 134,000 px each; `bg111_13` 0): rock under the game's fringe, stilts under small floating cubes, a block beside the waterfalls.

### Faults left (proposal A; all on the page, section 8)

- On every map: legs now pillars show from the back (180°, and 90° for the other edge); a block is a whole cell wide, so a narrow game leg becomes a broad block (`bg111_06`, `bg111_12` at 180°); pale fringe-rock front faces next to the game's dark brick (`bg111_06` 270°, `bg111_10` and `bg111_07` 180°); legs the stock camera sees from the side stay as in round 3; pointed feet stay points; 37 to 115 rows of rock points per map stay see-through where a backing would show at 0°.
- `bg111_03`: deepest leg's lower third a sheet; sky slit between two new pillars at 90° (enclosed sky 5,506 → 8,256 px) and a small hole near the arch; dark sliver under the middle at 270°; the building on the right still a frame with holes (270°, 180°).
- `bg111_10`: see above; at 180° a pale -x face beside a dark block corner; at 270° a thin dark leg stays a sheet.
- `bg111_01`: sky windows in the walls at 90° and sawtooth sky at 270° (as round 3), a dark leg sheet at the 90° right edge, a new deep pillar and a pale lone sheet at 180°.
- `bg111_02`: a hole with a pale piece of the game's side at 270°. `bg111_04`: a sliver at the 90° right edge; two new pillars like an arch and a thin dark pillar at 180°. `bg111_05`: a sky triangle at 90° left, small slits at 270°.
- `bg111_07`: a pale face hanging at 180°; the thin dark stand at 270°; teal flecks. `bg111_08`: a waterfall tile on the side of a block that now hangs deeper (90°, 180°), slivers at the right at 180°. `bg111_09`: a small dark sliver at 90°.
- `bg111_11`: round 3's comb of slits at 180° is gone, but a needle and slivers remain; three dark slivers at 90°; the frame on the left at 270° stays. `bg111_12`: a full-cell dark block hanging at 180°; a thin stand and rock-point notches at 90°; thin sheets at 270°.
- `bg111_13` (marked done by the user): two blocks hang deeper at 180°. `bg022_01`: a notch at 90°, the slot of sky at 180° stays. `bg206_01`: a slab a little lower at 180°; its open frame is the game's.

### What it means for the editor (described, not changed)

- The edits format names a tile by a new face pointing -x or -z; `parse_edit` refuses any other sign and `formatEdit` writes only `-x`/`-z`. A front face would be named `+x 12 3 7 side +x 12 4 9`; no other new face points +x/+z, so the name is unambiguous and old files stay valid.
- To change: the generator (direction in `hs_edit`, parser accepts `+x`/`+z`, matching by direction, eyedropper records, re-cut facing +x/+z); the editor (`formatEdit`, tile key and "Fill" by plane and direction, no mirroring on front faces); the README's format section. In the prototype front faces are skipped by the edits.
- A front face exists only where the 0° test says hidden, so a change to the test can add or remove some; painted tiles whose face went away are counted as missed, as today.

### Tried and dropped

- Thickening legs with back walls only (a flap at 90°); front faces tested against the mesh alone (60 px at 0°); a coarser test (1 to 3 px at 0° on five maps); rectangular front faces (half-step slivers under diagonal feet); filling under pointed feet (lone flags); no backing (a notch through `bg111_03`'s pillar at 270°); front faces continuing the column above (water under waterfalls). Considered, not built: a slanted side along the 0° view (edge-on at 180° too, and not nameable by the editor).

### Checks

- Census (`r4/tools/census.sh`, today against both versions, all 398 files): 382 identical, the same 16 changed as in round 3; `bg112_01` and every ground map byte for byte as today (`r4/census.txt`).
- Front: all 16 rendered at 0° with cut-out texels, version A: 0 pixels changed (asserted by `r4/tools/mkpage.py`).
- Built with `-Wall -Wextra -Werror`; run under the address and undefined-behaviour sanitizers on all 398 files in both versions (796 runs, `r4/tools/san.sh`, log `r4/tmp/san.log`): no error, same output as the plain build.
- Cost: the brute-force hidden test takes 0.03 to 2.4 s per map offline (round 3: 0.01 to 0.25 s). In the game it would need a grid over the triangles, and the texture's alpha would need plumbing (from the loaded texture, or derived at install time).
- `mod/edits/`: none of the 16 has painted tiles. Nothing there was written. The game was not run; a test in the game is still needed (zoom and texture filtering).

### Pictures

- Page: `analysis/ticket34/r4/page/index.html` (published above). Hand-written parts: `r4/page/notes.html`, `r4/page/top.html`; made by `r4/tools/page.py` and `r4/tools/mkpage.py`.
- `r4/page/img/legs-{today,r3,h,v}.jpg` and `legs-close-*.jpg` (`bg111_03` at 270°); `spot-{today,r3,h,v}.jpg` (`bg111_10` at 90°); per map `MAP-YAW-{r3,h,v}.jpg`, close-ups `MAP-YAW-close-{r3,h}.jpg`, 0° `MAP-0-h.jpg` and `MAP-0-vchanged.jpg` (h = proposal A, v = version B). Numbers: `r4/page/img/stats.txt`, generator counts `r4/gen/stats-{h,v}.txt`.
- Review sheets: `r4/look/rev-MAP-close.jpg`.

### The question for the user

1. Which version goes into the mod: A (blocks, 0° kept), B (blocks, 0° changed), or neither?
2. The legs as pillars: closed from every angle, so they also hang as pillars at 180°. Is that what you want, or do they read as stilts?
3. Are the faults left (section 8 of the page) acceptable for now?
4. Should the editor learn to paint the front faces, in this ticket or a new one?
- Either way, going into the mod needs the texture's alpha in the generator and a faster hidden test, then a test in the game.

## Round 5 (2026-12-06): one proposal, checked by geometry checks

Previews only. Nothing is in the mod, the game was not run, and `mod/src/` and `mod/edits/` were not touched. Work files are in `analysis/ticket34/r5/`.

Page: https://claude.ai/artifact/MLF63vzj3Asobe3oxNTa7W ("This is what I propose", source `r5/page/index.html`).

### The checker (`r5/src/check.c`, built by `r5/build.sh` into `r5/build/check`)

- **Input:** the game's mesh and atlas, plus the generator's output. The new faces drawn at 0° and the new faces drawn turned are separate inputs, with the list of the game's triangles left out when turned.
- **How it renders:** the game's camera (orthographic, 30° down) at 0°, 90°, 180° and 270°, or at any yaws given, on a 1920×1080 picture. See-through texels are cut out.
- **Output:** one line of numbers per angle, a picture with the flags tinted, and a flags file with one byte a pixel.
- **The checks:**
  - **Bare 2D faces:** a visible face with no solid behind it. Rays go along ±x and ±z from just behind the face. The ray straight back must find the face that closes the body, and the other axis must be closed on at least one side. Faces with solid on both sides are skipped. This catches the game's own flat strips.
  - **See-into:** the nearest face points away and the point in front of it is inside; or a cut-out texel more than 1 step above a column's underside shows solid behind.
  - **Holes:** sky enclosed on every side.
  - **Slits:** a closing of the outline by 1/8 of a cell (half-size), minus the outline.
  - **Slivers:** an opening of the outline by 1/16 of a cell (half-size).
  - **Noise:** a 2×2 denoise, then pieces smaller than 1/32 of a cell's area are dropped.
  - **Stilts:** on a 1/4-cell grid, the depth of solid under each game top. A top-hat over a disc of 1.25 cells deeper than 3 steps is a stilt. Reported as cells, and as the pixels where it shows below the body.
  - **Volume below the fringe:** the sum of each column's thickness beyond the 75th percentile of the game's fringe thickness, in cell×steps.
  - **Fins:** a bare face whose straight-back ray meets an off-axis face less than 1 cell away. These are walls past rounded tower corners, counted apart from bare faces.
  - **Changed pixels at 0°:** the game's mesh alone against the game's mesh plus the 0° faces.
- **How to run it:**
  - Build: `r5/build.sh` (`SAN=1` adds sanitizers).
  - Generate: `r5/tools/gen.sh VARIANT [T34 [MAPS]]`.
  - Check: `r5/tools/chk.sh VARIANT`. Variants: `today`, `r2a`, `r3`, `r4a`, or a name made by gen.sh.
  - Tables: `r5/tools/table.py today r4a s` and `r5/tools/overlap.py today s`.
  - Debug one pixel: `PICK=x,y`.
- **Validation:**
  - Your screenshot spot (`bg111_10` at 90°, round 2 A): 21,717 bare px and 22,466 stilt px. Today has 38,928 bare px there; the proposal has 0.
  - Round 3's legs (`bg111_03` at 270°): 41,117 bare px; the proposal has 7,408.
  - Round 4 A's pillars (`bg111_03` at 180°): 59,726 stilt px against 5,741 today; the proposal has 0.
  - `bg013_01` and `bg170_05` with today's generator: 0 on every check.

### The rule (one rule, no per-map tuning; `r5/src/hidden_sides.c`, mode `T34=124928`)

1. **Blocks:** round 4 A's blocks. Every cell of a floating map is one block from its top down to an underside, closed by −x/−z walls and +x/+z front faces.
2. **The underside:**
   - Round 3's thickness is carried back from the front, and a cell's own fringe is capped at the map's usual fringe thickness.
   - A cell is attached to a lower front neighbour only where the game's own cliff reaches that neighbour's top.
   - It stays at least 1 step below the top, rounded to whole steps.
   - It is never more than 2 steps deeper than any of its 8 neighbours. This taper replaced round 4's legs.
3. **Hidden when turned:** the game's side triangles that hang below their block's underside, its cut-out rock-point rows, and the row just above the underside where the game's column goes on below. Front faces take their place, from the underside up to the game's side that is left.
   - Where a cell stands above a lower neighbour and the hiding took part of the game's cliff away, a front face also closes that band.
   - Front faces use tiles with no see-through texels (from the atlas alpha), with the rock points only on the lowest row.
4. **At 0°:** the game's mesh is drawn whole and the front faces are not drawn.

### The table (16 floating maps; 90°, 180° and 270° summed; pixels on 1920×1080)

| check | today | round 4 A | proposal |
|---|---:|---:|---:|
| bare 2D faces | 4,067,154 | 846,686 | 296,258 |
| see-into | 1,539,300 | 393,369 | 143,334 |
| holes | 982,794 | 639,119 | 175,508 |
| slits | 23,005 | 22,743 | 24,201 |
| slivers | 0 | 0 | 2,983 |
| stilts (px) | 575,879 | 2,125,721 | 8,019 |
| stilt cells | 170 | 217 | 1 |
| volume below the fringe (cell×steps) | 8,442 | 955 | 3,691 |
| fins | 1,337,532 | 1,338,385 | 1,312,601 |
| changed px at 0° | 0 | 0 | 0 |

- Per map and per check, today against the proposal: on the page, and in `r5/chk/{today,s}/MAP.txt`.
- **Mid-turn** (15°, 45° and 75° summed, today against the proposal): see-into 1,052,873 against 68,755; bare 127,378 against 119,857; holes 82,491 against 60,573; slits 8,064 against 18,609.
- **Census:** all 398 map files, today's generator against round 5. 382 come out byte for byte the same with an empty hide list, `bg112_01` included. Only the 16 floating maps differ (`r5/census/census-final.txt`).
- **Sanitizers** (UBSan and ASan, on the 16 maps and `bg112_01`): clean.

### Compromise

No rule passes every check. Holes and slits give the most. Holes: 175,508 px against 982,794 today; 88,479 of them are new or moved, sky between blocks whose undersides don't meet. Slits: 24,201 against 23,005 today. The volume below the fringe is 3,691 cell×steps, against 955 in round 4 A, which had stilts.

### What remains (with place)

1. **Fins:** 1,312,601 px, of which 1,223,775 are at the same pixels as today. These are ticket 27's eaves walls past rounded tower corners, and ground maps have them too. Suggest a new ticket.
2. **Front faces in front of rounded corners** (49,279 new bare px): `bg111_01` at 270° (7,055 px, box 1606,391 to 1652,572), `bg111_09` at 90° (1,761), `bg111_05` at 90° (1,504).
3. **The pit walls on `bg022_01`:** 51,795 bare px, the same as today. Not the underside.
4. **Sky between blocks (holes):** `bg111_04` at 180° (9,425 px), `bg111_01` at 90° (6,825), `bg111_12` at 270° (5,994).
5. **Saw-toothed feet** (half tiles of the game's rock points between front faces):
   - Slits: `bg111_11` 6,410 px and `bg111_12` 6,531 px, mostly at 90°; `bg206_01` at 180° 820 px.
   - Tried: replace the whole foot below the unbroken part of the game's side (`T34_CONTIG=1`). Bare got worse on 15 of the 16 maps (296,258 to 407,037), so it was dropped.
6. **One stilt:** `bg111_06` at 90°, 1 cell, 8,019 px.

### Hiding the game's triangles in the mod: feasible (used)

- **How:** the hook already replaces the game's group draw call. The vertex pointer is set to `&mesh[first]` at that point, and the hook can call `set_vptr` and `draw(cmd, 3, n)` again; it already does once for its own faces. Topology 3 is a non-indexed triangle list, copied into the renderer's ring. So the hook can draw the kept stretches of the group, or a packed copy of the kept triangles with colours refreshed every frame, like `hs_update_colours`.
- **What the hook would do:**
  - With `yaw_view_degrees()` (`mod/src/yaw.h`) at 0: draw the group as the game does and nothing new. This keeps the 0° view at 0 changed px.
  - At any other value, including mid-turn during the 0.3 s turn: draw the kept triangles plus all new faces, front faces included. The rock points vanish on the first frame of a turn.
  - The hook does not read `yaw_view_degrees()` today.
- **Also needed:** the hide list per map, built at install time from the atlas alpha (as `story-rooms.txt` is), so nothing is done by hand per map.
- **Open points:**
  - `glow.c` and `ground.c` ray tests still see the full mesh.
  - Front faces are not paintable in the editor; the edits format has no +x/+z faces.
  - The prebuilt-buffer path is not covered.
  - Up to 98,433 new vertices on one map (`bg022_01`): the ring's capacity is not checked.

### Pictures

- Page images: `r5/page/img/MAP-YAW.jpg` (today left, proposal right, 16 maps × 0°, 90°, 180°, 270°) and the close-ups `r5/page/img/close-*.jpg` (checker colours).
- Flag renders: `r5/chk/{today,r2a,r3,r4a,s}/MAP-YAW.jpg` and `.flags`.
- Review sheets: `r5/look/`.
- The page is built by `r5/tools/pairs.py` and `r5/tools/page.py` from `r5/page/template.html`.

## Round 6 (2026-12-06): the user's faults with round 5's proposal

Previews only. Nothing is in the mod, the game was not run, and `mod/src/` and `mod/edits/` were not touched. Work files are in `analysis/ticket34/r6/`.

Page: https://claude.ai/artifact/9JfJAsfcU81P1tHt71yuZ8 ("This is what I propose", round 6; source `r6/page/index.html`, built by `r6/tools/page6.py` from `r6/tools/page6-body.html`).

### The rule (`r6/src/hidden_sides.c`, mode `T34=4188160`: round 5's 124928 plus five bits)

- **131072, the pit.** No new face where four level rays from it, one along each axis, all meet the game's own rounded or sloped wall, turned toward it, within 12 cells.
  - The mod needs the game's mesh in a grid for these rays (the checker uses a 0.25-cell grid).
- **262144, lower tops.** A game top or ceiling under its cell's underside is left out when turned.
- **524288, least thickness.** Every block reaches at least one cell (1.0 = 2.45 steps) under its top. Where the map's usual fringe thickness is less, it reaches that instead (`bg206_01`: 1.3 steps).
  - Round 6 first tried the map's usual thickness everywhere. It made `bg111_06` at 180° a massive slab, so it was dropped.
- **1048576, whole tiles.**
  - When one half of a see-through or cut-out tile is left out, its partner half goes too.
  - A see-through fringe tile under the top goes as well.
  - So does the game's side under a tile left out part-way down, down to the underside.
- **2097152, smoothing.** A cell deeper than both neighbours along x or z comes up (unless it holds a cliff); one shallower than both goes down. Then the round 5 taper runs again.
- **0°: unchanged.** The game's own mesh alone; drawing the turned scene at 0° made `bg111_01` worse.
- **Kept opt-in, not used:**
  - `4194304`: see-through tiles at a block's foot. It did not touch `bg022_01`'s lattice, which is the new front faces' rock points.
  - `T34_CONTIG`.
  - `T34_MINTHICK`.

### The checker's additions (`r6/src/check.c`)

- **Per picture:**
  - tops with no side under them (the point 1.5 steps below the top is not inside the solid);
  - loose pieces (non-sky regions smaller than 3 cells that face one way);
  - new faces inside an enclosed pit;
  - the bottom outline against its running median.
- **Per map:**
  - The user's depth check: open sides less than one cell deep. An open side is one where the neighbour is missing or a step or more lower. Sides facing into a pit are not counted.
  - Rim roughness (a), rim teeth (b), the same two on the lowest visible point, and steps along a straight outer wall.
- **Why round 5 missed the faults:**
  - The pit walls were closed blocks, and nothing tested pits.
  - The loose tile was a textured game face, and nothing tested attachment.
  - Only too-deep (stilts) was measured, never too-thin.
  - The sliver was counted (45 px) but read as noise.
  - There was no outline measure.

### "1" in the user's check

It means **one cell**, not one height step. Round 5's thin stair tiles on `bg111_09` (cells 2–5, 8–9) were already exactly one step deep: their sides ran from 13 to 14 steps. The user saw them as having no thickness.

Open sides less than one cell deep:

| | today | round 5 | round 6 |
|---|---:|---:|---:|
| all 16 maps | 53 | 26 | 14 |

The 14 left in round 6:
- `bg206_01`, 9: a thin deck by design.
- `bg111_06`, 3, at (12,3): a checker reading fault. The block's sides reach 6 steps down.
- `bg022_01`, 2, at (15,9) and (11,13): on the pit's funnel slope.

### Jaggedness (`bg111_13`)

None of the measures separates `bg111_13` from the accepted maps. Round 5 values:

| measure | `bg111_13` | other maps |
|---|---:|---|
| rim roughness (a), steps per rim cell | 0.18 | 0.01–0.79 |
| teeth (b) | 0 | up to 6 |
| steps along straight walls | 26% | 5%–59% |
| outline (c), px | 11,721 | 7,843–35,934 |

What changed on `bg111_13`:
- The saw-tooth half tiles under corners at 90° and 270° are gone (slits 2,862 → 0, slivers 216 → 0).
- The underside still steps with the tops; on a wall of regular arches that shows.
- A rule that levels the underside along each straight outer wall is offered on the page, not built: it would change the rock maps the user accepted.

### The table (16 maps; 90°, 180° and 270° summed; pixels on 1920×1080)

| check | round 5 | round 6 |
|---|---:|---:|
| bare 2D faces | 296,258 | 244,880 |
| see-into | 143,334 | 137,641 |
| holes | 175,508 | 165,098 |
| slits | 24,201 | 10,046 |
| slivers | 2,983 | 247 |
| stilts (px) | 8,019 | 8,054 |
| fins | 1,312,601 | 1,283,969 |
| tops with no side under them | 184,213 | 164,114 |
| loose pieces | 17,085 | 10,380 |
| new faces in an enclosed pit | 87,083 | 1,213 |
| jagged outline | 286,366 | 276,453 |
| sides less than one cell deep | 26 | 14 |
| rim teeth | 29 | 23 |
| volume below the fringe (steps) | 3,691 | 3,726 |
| stilt cells | 0.56 | 0.94 |
| pixels changed at 0° | 0 | 0 |

### The user's points

1. **The pit, `bg022_01`:** purple; pit px 87,083 → 1,213, left along the far rim. The columns and the lattice at the feet are unchanged from round 5: the game's pillars, and round 4's rock points at the foot of each block.
2. **Screenshot 2:** `bg111_01` at 0°, the game's own view. It is pixel for pixel today's and the unmodded game's. Turned-scene-at-0° numbers: holes 4,557 → 13,248, bare 3,028 → 8,559, 146,771 px changed. A separate ticket if the user wants the game's 0° holes closed.
3. **`bg111_09` at 90°:** the loose tile (the passage floor under cell (17,5)) is gone, and the flaps are evened out; loose px 4,318 → 0.
4. **`bg111_09` at 270°:** the stair blocks now go 3 steps down, and the sliver at cell (1,7)'s +z side is gone.
5. **`bg111_13`:** see Jaggedness.

### No regression against round 5

- Every changed region on every map and angle was looked at (`r6/look/dg-*.jpg`, from `r6/tools/pixdiff.py` and `r6/tools/diffsheet.py`).
- Changes are fixes, or bottoms one step deeper or evened out.
- Unchanged pictures: 0° everywhere; `bg021_05` 270°; 180° on `bg111_01`, `_02`, `_05`, `_06`, `_07`, `_10`, `_11`, `_13`; `bg206_01` 270°.

Checker increases (`r6/tools/worse.py r5 g`):
- `bg206_01`, bare +10,596 px: the picture is the same at 270° and 845 px different at 180°.
- `bg111_04`, bare +1,606: its deeper new sides.
- `bg021_05` at 90°, bare +432.
- `bg111_08` at 90°, holes +722: a narrow gap between two blocks now has a ledge across its bottom.
- `bg022_01`: 0.38 stilt cell.

### What remains (with place)

- Sides less than one cell deep: 14, listed above.
- Pit faces: 1,213 px on `bg022_01`'s far rim.
- `bg111_08` at 90°: the 722 px gap hole.
- Loose pieces: 10,380 px, all present in round 5 (`bg021_05` 6,103, `bg022_01` 4,047, `bg111_03` 198, `bg111_12` 32).
- `bg111_13`: the stepped underside, the user's call.

### Checks

- **Census** (`r6/tools/census.sh`, mode 4188160): 382 of 398 map files are byte for byte today's with an empty hide list. The 16 that differ are exactly the floating maps.
- **Sanitizers** (`SAN=1 r6/build.sh`): the generator on all 16 maps and the checker show no errors, and the generator's output is byte-identical to the normal build.
- **Not done:** a check halfway through a turn.

### Pictures

- Page images: `r6/page/img/MAP-YAW.jpg` (round 5 left, round 6 right), the close-ups `p*.jpg`, and the user's screenshots `user-*.jpg`.
- Clean renders: `r6/clean/{r5,g}/`. Flag renders: `r6/chk/{today,r5,g}/`.
- Review sheets: `r6/look/` (`dg-*.jpg` are all the changes against round 5; `s16-g-*.jpg` are the 16 maps per angle).

## Round 8 (2026-12-07): the user's rule for edge blocks and jagged ends

Previews only. Nothing is in the mod, the game was not run, and `mod/src/` and `mod/edits/` were not touched. Work files are in `analysis/ticket34/r8/`. Round 8 builds on round 7's work files (`r7/src`), which it found unfinished; round 7's backings and lids are part of it.

Page: https://claude.ai/artifact/95mgfD8sqk5G4ucX2kqENP ("Ticket 34 round 8"; source `r8/page/index.html`, built by `r8/tools/page8.py` from `r8/tools/page8-body.html`, pictures by `r8/tools/page8img.py` and `r8/tools/camviews.sh`).

### The user's rule as checks (`r8/src/check.c`, `r8_checks`)

On the turned scene, per island (top cells joined side by side), on every open side of an edge cell (9 samples a side; sides facing into a pit are left out):
- **missing:** an edge side with no face at all.
- **flatbad, flatdev:** a side whose bottom is more than 1/8 step off the island's base (its lowest side bottom), and how far off, summed in steps.
- **runbad:** a straight run of edge whose bottom is not one line (the user's straight line along the bottom).
- **cornbad:** a corner whose two sides end at different heights (front shorter than side).
- **tri1:** a side triangle with a diagonal lower edge and nothing on its plane just below it (the user's yellow triangle). **tri1base:** those within a step of the island's base, the jagged ends the line along the bottom would find.
- **gaps:** round 7's small sky gaps, split by where the view ray goes: inside a block more than a step under its top, at a block's top edge, or through the map's own outline (under no block).

### The rule (`r8/src/hidden_sides.c`, `T34=29353984` with `T34_R8=31`)

`T34=29353984` is round 6's 4188160 plus round 7's backings (8388608) and lids (16777216). `T34_R8` bits:
- **1, flat base.** Each island's blocks all go down to the deepest underside round 6 gave any of them. Nothing round 6 drew is raised or removed. Board backs are not drawn for a hidden game triangle.
- **2, exact front fill.** Under each edge block's front face, each eighth of the cell is filled from the base up to the game's side foot, cut at whole steps, less the game triangles kept on that plane.
- **4, whole tiles.** Where a front piece's source tile does not cover the piece (a tile drawn as one triangle or a slanted strip), the rest is filled from the nearest whole opaque tile of the same wall.
- **8, no rock points on the base row.** The new faces on the lowest row use plain wall tiles, not the cut-out rock-point tile. This replaces round 5's rock points along the lowest row.
- **16, closed behind the game's rock points.** Round 7's backings no longer skip the rows at a column's foot: with a flat base, the game's rock points sit part-way up a wall (sky showed through them on `bg111_02` at 90°).

### The table (16 maps; 90°, 180° and 270° summed; pixels on 1920×1080; all in round 8's frame)

| Check | Today | Round 6 | Round 8 |
|---|---:|---:|---:|
| flatbad (sides) | 1,869 | 1,946 | 21 |
| flatdev (steps) | 12,559 | 13,235 | 17 |
| runbad | 1,090 | 274 | 15 |
| cornbad | 641 | 33 | 7 |
| missing | 9 | 0 | 0 |
| tri1base | 288 | 27 | 46 |
| tri1 | 2,087 | 252 | 277 |
| gaps (regions / px) | 4,819 / 740,298 | 1,081 / 59,175 | 83 / 5,860 |
| holes | 890,598 | 148,884 | 44,657 |
| slits | 19,049 | 8,181 | 3,092 |
| loose | 436,236 | 9,940 | 0 |
| stilt px | 577,386 | 6,152 | 0 |
| teeth | 58 | 23 | 0 |
| bare | 4,426,373 | 197,305 | 180,709 |
| seeinto | 1,252,012 | 116,701 | 127,594 |
| fins | 1,036,215 | 993,796 | 1,075,034 |
| volume under the fringe (cells) | 8,442 | 3,726 | 26,996 |
| changed px at 0° | 0 | 0 | 0 |

Gaps split by place (round 6 → round 8): inside a block, more than a step under its top, 335 (38,162 px) → 7 (294 px); at a block's top edge 674 (13,903 px) → 30 (545 px); through the map's own outline 61 (4,753 px) → 46 (5,021 px).

### The user's pictures

- **`bg111_02`:** front, level with the base (the view under the spike in picture 1) and turned, round 6 beside round 8 (`r8/page/img/bg111_02_c0_t00-{front,level,turned}-{r6,r8}.jpg`). The bottom is one straight line; no single triangle at the base (tri1 0 on this map).
- **Round 7's seven pictures** (in-block gaps, round 6 → round 8): `bg111_11` 270° 12 → 0; `bg111_01` 270° 12 → 0; `bg111_02` 270° 18 → 1 (14 px, a notch at a rounded top edge, as in round 6); `bg111_03` 270° 13 → 1 (26 px, the same kind); `bg111_05` 90° 20 → 2 (62 px: a top-edge notch and a small notch beside a rounded corner, smaller than round 6's); `bg111_07` 90° 17 → 0; `bg111_10` 270° 65 → 0. Pictures: `r8/page/img/MAP-YAW-{r6,r8,close}.jpg`.
- **`bg111_08` at 90°:** round 6's 722 px hole is closed (27 in-block gaps → 0). One 112 px wedge of sky is left past the island's outer corner, the map's own outline.

### What remains (with place)

- **tri1base 46:** `bg022_01` 30, in and at the round pit (its pillars and rim, facing into the pit); `bg111_10` 16, all round cell (10,10), 1 to 3 steps above the base, behind other blocks at the three angles (checked at sample points).
- **flatbad 21:** `bg022_01` 8 (the four pillars in the pit keep their own bottoms), `bg111_10` 4, `bg206_01` 9 (the thin deck, whose bottom is the game's zig-zag fringe; 0.13-step differences).
- **In-block gaps 7 (294 px):** hairline slits at wall corners on `bg111_08` 270° and `bg111_10` 180°, and five notches beside rounded corners (`bg111_02` 90°, `bg111_05` 90° and 270°, `bg111_07` 270°). The slits and three notches are as in round 6; two are smaller than round 6's.
- **Rises against round 6** (each map's biggest change looked at; walls where there was sky, no holes): fins +81,238 and seeinto +10,893 (walls behind rounded corners and eaves now reach the base); bare on `bg206_01` 180°/270° and `bg111_06` 90° (a new deeper wall with no wall behind it); holes on `bg021_05` 180° (+7,555: the slot between two tall columns is now closed at its top by the deeper base of an island behind it, so its sky counts as enclosed).
- **The map's own outline:** sky between two separate islands or past an island's outer corner stays (the wedges on `bg111_04`, `bg111_09`, `bg111_08` 90°).
- **The cost of the flat base:** the volume under the game's fringe goes from 3,726 to 26,996 cells, and tall parts read as solid blocks. On 2026-11-29 the user said closing a map down to its lowest point "is like turning a slim and slick body into a cube"; on 2026-12-07 they asked for one flat base. Round 8 follows the newer request, per island.

### Checks

- **Census** (`r8/tools/census.sh`, `T34=29353984`, `T34_R8=31`): 382 of 398 map files are byte for byte today's with an empty hide list. The 16 that differ are exactly the floating maps.
- **0°:** 0 changed pixels on all 16 maps.
- **Sanitizers** (`SAN=1 r8/build.sh`): the generator on all 16 maps and the checker show no errors; the generator's output and hide lists are byte-identical to the normal build.
- **Not done:** a check halfway through a turn; a run in the game.

### Pictures and files

- Page images: `r8/page/img/` (round 6 left, round 8 right). Clean renders: `r8/clean/{r6,e}/MAP-YAW.jpg` (round 8 is variant `e`). Check numbers: `r8/chk/{today,r6,e}@c/MAP.txt`, totals in `r8/sum-final.txt`. Gap lists: `r8/gaps/{r6,e}/MAP.gaps`; gap sheets `r8/look/gaps-e/`.
- Tools: `r8/tools/genp.sh e 29353984 31` (generate), `chkp.sh e c` (check), `cleanp.sh e c` (renders), `sum.py today@c r6@c e@c` (table). The checker's `CAM=A,P` gives the extra views of `bg111_02`.

## Built into the mod (2026-12-07)

Round 8's rule is the mod's default for floating maps, with no switch; the editor shows the same result. Tested in the game on `bg111_02` and `bg111_05` (at the four Quarter Turns), and on Almorica. Preview page: https://claude.ai/artifact/KrmDsabnSZJ2jrSPs6ZBVR. Work files: `analysis/ticket34/r9/` (offline), `analysis/ticket34/build/` (game).

### Starting measurements (round 8's prototype as it stands)

- **Build time** (`r8/build/hstest.r5`, one core, offline): 1.1 s (`bg111_11`) to 4.7 s (`bg111_10`) per map; `bg206_01` 0.09 s. In the game that would be a stall of seconds on the render thread when the map loads.
- **Where the time goes** (callgrind, `bg111_11`): 69% in `cg_hit` (the backings' set-back rays, 1.2 M calls, each looping over every triangle in the cell's column), 10% in `tile_partner` (from `solid_tile`), 6% `stock_covers`, 6% the pit test (`r6_offax_piece`, rays over the whole mesh).
- **New vertices** (all drawn when turned; the 0° set in brackets): 98k (23k) `bg111_11` to 303k (60k) `bg111_12`; `bg022_01` 189k (52k). Today's generator: 6k to 23k.
- **The atlas alpha** is two-valued on all 16 maps: 0 or 251 to 255, nothing between. So a 1-bit mask (cut out or not) gives the generator exactly what the `.rgba` file gave it.
- **The game's vertex ring** (analysis copy): the renderer copies each draw's vertices into one shared ring (`0x1400809c0`): if the draw does not fit after the last one it starts again at 0, and nothing checks that a single draw is smaller than the ring. Its size is set at device creation (`0x140057fd3`, twice a value from the device settings); measured in the game below.

### The port (`mod/src/hidden_sides.c`)

- Round 8's source, with its mode fixed: `T34_MODE` 29353984 and `R8_MODE` 31 are constants (a function the compiler folds), so the trials round 8 does not run are dead code. Every `getenv` is gone: the trial overrides take their defaults, the debug prints and the analysis-only checks (`T34_CHECK`, `T34_GRID`, `R8LOW`, `R8SPAN`) are removed. Made by `r9/port.py`, `port2.py`, `port3.py`, `port4.py` from `r8/src/hidden_sides.c` (copy in `r9/proto_r8.c`), then the speed-ups below by hand.
- **In:** `hs_build_full(..., cutout, out)` takes the atlas's cut-out mask (1 bit a texel, `HS_CUTOUT_BYTES`), in place of `T34_ALPHA`'s `.rgba` file. The generator turns it back into the 0/255 alpha bytes it read before, so nothing else changed.
- **Out:** `hs_faces` gains `v0`/`src_first0`/`count0` (the Default View's subset, in `v`'s order: what `front0.py` cut out of the prototype's output), `turned` (per new triangle), `hidden` (per game triangle: the prototype's `T34_HIDE` list), `floating` and `cutout_used`. On a map that doesn't float `v0` is `v` itself. `hs_view_range` gives a group's run for either view; `hs_update_view_colours` lights only the view drawn.
- **Same output as round 8's prototype:** `r9/cmp.sh` runs the mod's generator (`tools/hstest`, built from `mod/src` by `r9/build.sh`) on the 16 maps with their masks: the turned set, the 0° set and the hide list are byte for byte round 8's (`r8/gen/MAP.e.bin`, `.e.0.bin`, `.e.hide.txt`) on all 16, after every speed-up below. So round 8's checker numbers (`r8/sum-final.txt`) hold for the mod's output as they are.
- **Census** (`r9/census.sh`, all 394 map files, today's generator from git HEAD against the mod's, once without a mask as the game builds a ground map and once with the map's own mask): 378 are byte for byte today's in both, with an empty hide list and no turned-only triangle; the 16 that differ are exactly round 8's floating maps (`r9/census/census-maps.txt`). `tools/editor/meshes.py floating`, which asks the generator, lists the same 16.
- **Sanitizers:** `SAN=1 r9/build.sh` then `r9/cmp.sh`: no errors, the same output (`r9/cmp-san.txt`).

### The open engineering, and how each was solved

- **The slow hidden-face test, and speed overall.** Three speed-ups by hand, each checked with `r9/cmp.sh` (output unchanged):
  - `tile_partner` is memoised per triangle and axis;
  - the pit test's level rays go through a grid of the game's triangles by cell (`mg_build`), in place of the whole mesh;
  - the set-back rays (`cg_hit`) skip a triangle whose bounds they miss, and tops and zero-area triangles (`cg_info`).
  
  `bg111_12` went from 69 G to 28.7 G instructions (callgrind, `r9/cg4.out`; now `stock_covers` 53%, `cg_hit` 25%). Offline build times are 29 ms (`bg206_01`) to 1,145 ms (`bg111_12`); the per-map times are in `r9/cmp-final.txt`. In the game the build runs on a worker thread at below-normal priority, from a copy of the mesh: the game never waits. The map shows without its new faces until the build is done, during the fade-in. Measured: Almorica 29.5 ms, `bg111_02` 777 ms, `bg111_05` 1,346 ms. One build at a time, since the generator keeps scratch in statics.
- **The pit test's mesh grid:** done, as above (`mg_build`).
- **Front faces in the editor:** left to ticket 48. The editor shows them (turned view) but doesn't paint them: the brush says "a floating map's base is edited in ticket 48", and hovering one names it. Painting tiles elsewhere is unchanged. `HS_RECORD_TILES` (the editor's tile record) now clears its current-tile state in `emit_front_piece` and `emit_back`, so a base face never borrows the last painted tile's record; the geometry is unchanged (checked with `cmp.sh`).
- **The vertex budget, and the game's buffers.** Two limits matter:
  - **The vertex ring** is 33,554,432 bytes (measured in the game). The hook draws the new faces in pieces of at most an eighth of it (about 116k vertices).
  - **The game's frame allocator** is 17 MB, double-buffered (`[0x140f6c030]+0x1d8`). At replay the game merges a draw into the previous one of the same kind (`0x14018b280`), copying both into a new allocation each time. The first build therefore **crashed on `bg111_05` at its first Quarter Turn**: three 116k pieces became three growing copies, and the allocator ran out. The game then `memcpy`s to the NULL it got (exe `0x18b363`, log `build/mod-crash-bg111_05.log`).
  
  The fix:
  - Before each piece of a draw of 16,384 vertices or more, the hook records an empty line-strip draw (`draw(cmd, 2, 0)`, a kind the game doesn't merge), which breaks the chain.
  - `FRAME_BUDGET` (12 MB): a turned view with more new faces than that would draw `v0` as at 0°, with a log line. None of the 16 maps reaches it; `bg111_12` is the largest at 10.9 MB.
  
  Measured on `bg111_05` (`build/fa.py`, the allocator read from the running game), in MB a frame:

  | Situation | MB a frame |
  |---|---|
  | Stock | 1.62 |
  | 0°, first build | 3.96 |
  | 0°, fixed | 3.51 |
  | Turned, fixed | 11.1–11.5 |

  No crash after the fix.
- **The glow and ground ray tests.**
  - The glow test (ticket 21) runs only on turned views (`glow.c` skips it at 0°). It now tests what a turned view draws: the game's kept triangles plus every new face. These go through a per-mesh grid of one-unit cells (`ray_grid`), walked along the ray, so 300k new vertices cost no more than a few cells. Over budget, or with no grid, it falls back to `v0` or to the whole list.
  - The ground ray (ticket 37's pivot) stays on the map's own mesh on purpose: the base isn't ground to stand on.
- **The texture alpha in the generator.** The game's atlas alpha can't be read from the DLL. So `meshes.py export` (run by `make install` and `tools/package.sh` with the editor's Python, `tools/editor/python.sh`, which has Pillow) writes `cutout-COUNT-SUM.bin` for each floating mesh: 1 bit a texel, 256 KB. The mod reads the one matching the mesh it builds. Which meshes float is asked of the generator (`meshes.py floating`, cached by the generator's source hash), so there are no per-map steps. Without a mask the base is still built, and the log says so.
- **Colours** are re-lit only when the game changes the mesh's colours, the view or the `hs.py` mode. Per-frame cost (log, 600 frames per view):

  | Map | 0° | Turned |
  |---|---|---|
  | Almorica | 0.019 ms | 0.026 ms |
  | `bg111_02` | 0.009 ms | 0.062 ms |
  | `bg111_05` | 0.034 ms | 0.057 ms |

### In the game

- **How:** save 001 is in Chapter I, where no floating map can be reached. So the floating map's file was copied over Almorica's (`bg003_01_c0_t00.dat` and `_t20.dat`, backed up in `build/bg-backup/`) for one session each, then restored; the hashes match `build/bg-before.sha256`. The save folder was backed up (`build/save-backup/`), and its hashes match `build/saves-before.sha256` at the end. Each load list was checked with 001 highlighted (`analysis/harness/t34-list-*.png`). The game ran muted.
- **`bg111_02`:** at 90°, 180° and 270° the base is closed with a flat bottom and no sky slots, as in round 8's renders (`r8/clean/e/bg111_02_c0_t00-*.jpg`). Log: 188,631 new vertices turned, 42,768 at 0°, 512 of 4,296 game triangles left out when turned. Pictures:
  - `analysis/harness/t34-fturn-{off,on}-{090,180,270}.png` (grid `build/fturn-offon.jpg`);
  - Far zoom `t34-fltfar-*` (`build/fltfar-grid.jpg`);
  - panned `t34-fltpan-*`.
- **`bg111_05`** (fixed build): closed and flat at the three turns. 277,128 new vertices turned, 54,663 at 0°, 584 of 4,484 left out. Pictures: `t34-f5-{off,on}-{000,090,180,270}.png` (grid `build/f5-offon.jpg`).
- **0° is stock:** Hidden Sides off against on in the same session differs only where things animate:

  | Map | Off against on | Off against off (control) |
  |---|---|---|
  | `bg111_05` | 50,095 pixels over 24 levels | 51,908 |
  | `bg111_02` | `build/f0-diff-offon-*.png` | `f0-diff-offoff.png` |

  On `bg111_02` the differences are the help ticker, sprites and floating crystals; the waterfall crops are in `f0-waterfall-crops.png`.
- **Almorica (ground map, the real one from save 001):** the mod at git HEAD against the final build, at the four Quarter Turns, in the same scene. The only differences are sprites, water and the cursor:

  | Yaw | Pixels over 24 levels |
  |---|---|
  | 0° | 37,439 |
  | 90° | 37,047 |
  | 180° | 20,010 |
  | 270° | 20,685 |

  This is the same range as HEAD against the first build. The build took 29.5 ms on the worker thread (5,097 new vertices). No crash, no stall. Pictures: `t34-alm-before-*`, `t34-alm-final-*`, diffs `build/alm-final-diff-*.png` (grid `alm-final-diff-grid.jpg`). Logs: `build/mod-before.log`, `mod-final-almorica.log`, `mod-after-bg111_02.log`, `mod-after-bg111_05.log`.
- **The editor:** headless shots (`r9/edshot.py`) of `bg022_01`, `bg111_02` and `bg003_01` (ground) at 0/90/180/270 are in `r9/editor/`. At 0° the editor draws the map whole plus `v0`; turned, it draws the map without the hidden triangles plus every new face, as the game does. The ground map is unchanged.
- At the end the game was stopped, and `dinput8.dll` and `tor-free-camera-edits/` were removed from the game folder (`tor-free-camera.ini` was there before and stays).

### What remains (with place)

- **`bg111_12` is untested in the game:** its width doesn't fit in Almorica's place. It has the most new faces (303k turned, 10.9 MB). By the measurements above it should use about 12.5 of the allocator's 17 MB a frame. If it were ever over, the 12 MB budget would draw it as at 0° rather than crash.
- **A lighter base** (merging coplanar tiles into larger faces) would cut the vertex count and the allocator use, leaving room on the biggest maps. If wanted, that's a new ticket, not this one.
- **Not done:** a check halfway through a turn in the game (mid-turn counts as turned, as everywhere in the hook).
- **Editing the base by hand:** ticket 48.

## Comments

- 2026-12-06, the user, triage, after the dispatcher explained ticket 34 and recommended ready-for-agent for 34 and 18: "ok do that for those then". Ready for an agent, previews first: nothing goes into the mod before the user has judged the previews.
- 2026-12-06, agent: round 2 built as previews only (two proposals A and B, one rule for all maps, ground maps byte-identical). Page: https://claude.ai/artifact/MyvTqRqHDFGRaPWmWC3VAg. Waiting for the user to choose A, B or neither.

- 2026-12-06, the user, on the round 2 preview, with a screenshot of one of its close-ups (today, proposal A, proposal B; kept as `analysis/ticket34/user-2026-12-06-bare-faces.png`): "furthermore none of the 2 proposals are without fault: (image). they both show 2d faces that are bare".
  - Before that the user asked "do you recommend a or b"; the dispatcher recommended B, on condition that the hole through the middle of `bg111_05` at 180° is closed and `bg112_01` stays as it is today. The user has not chosen between A and B.
  - Dispatcher's reading of the screenshot: in both proposals the new walls hang under the island as flat sheets with nothing behind or under them (in A long curtains, in B shorter flaps and one hairline sliver), so from the turned view they read as paper, not rock. The round 2 notes already say "the underside itself is not drawn". The "today" picture in that close-up also has a white band along its bottom, which looks like a fault of the picture.
- 2026-12-06, agent: round 3 built as previews only (one proposal: closed bodies, solid mid-wall tiles, a floating test that leaves bg112_01 as today). Page: https://claude.ai/artifact/LMpao6yNqrDLLSMmQbx5MH. Waiting for the user's decision; the faults left are listed in "Round 3".

- 2026-12-06, the user, on round 3: the dispatcher looked at `spot-now.jpg`, `bg111_10` at 90° and `bg111_03` at 270°, said bare flat pieces remain (a row of thin legs and pale sheets under `bg111_03` at 270°, a leg and pale faces on `bg111_10` at 90°), and recommended another round that closes the game's own narrow legs with hidden front-facing faces before anything goes into the mod, and a separate needs-triage ticket for the half-transparent tiles higher up the walls. The user: "go with your recommendation". The tiles are ticket 46.
- 2026-12-06, the user, while round 4 was being built (relayed by the dispatcher): "why is our approach not working well on the first try? we could attempt to supplant blocks underneath?"
  - Dispatcher's reading: per cell, a solid block from the cell's top down to the island's underside; emit the union's whole outer surface, so nothing can be a sheet; then deal with the stock view at 0° explicitly. Show both if they differ: (1) blocks with the 0° view kept at 0 changed pixels, (2) blocks allowed to show under the fringe at 0°, with the 0° before/after. The dispatcher has asked the user whether a small change to the stock view under the fringe would be acceptable; no answer yet.
- 2026-12-06, agent: round 4 built as previews only (blocks closed by hidden front faces; version A keeps the 0° view at 0 changed pixels, version B closes every block and changes the 0° view). Page: https://claude.ai/artifact/14RUnFqE3DUyw6zsNHes3C. Waiting for the user's decision; the faults left are listed in "Round 4".

- 2026-12-06, the user, on round 4 (the dispatcher had offered: put version A in, or first try hiding the game's deep strips when turned, or stop): "there's so many options just show me the end result only "this is what i propose" and i will check if theres anything minutely wrong with it. also, is there a way for you to check yourself if it's good? geometry checks or something".
  - Dispatcher's decision for round 5: no more menus. First a checker that measures the user's standards on the rendered geometry (no bare 2D faces, no stilts, no slivers or holes, front view unchanged, ground maps unchanged); then the agent iterates against it by itself, free to combine the blocks of round 4 version A with hiding the game's own deep fringe strips on turned views if the mod can do that; then one proposal with the checker's table. Version B (front view changed) is dropped.
- 2026-12-06, agent: round 5 built as previews only. There is a geometry checker (`analysis/ticket34/r5/src/check.c`) and one proposal: closed blocks plus the game's deep rock points hidden on turned views. Page: https://claude.ai/artifact/MLF63vzj3Asobe3oxNTa7W. Waiting for the user's review; what remains is listed in "Round 5".

- 2026-12-06, the user, on round 5's proposal, with four screenshots (kept in `analysis/ticket34/r5/user/`): "pretty sure the hole in the center is just purple, it seemed normal before, not talking about the today. There are still a few issues in the images I see here. I've attached all the images that have issues in them. Some of them don't seem to have a certain depth on their side, such as BG111_09, 270 degrees, where some of the ground tiles don't seem to have that thickness. We're very close. Everything that I haven't flagged is good. I have my suspicions about BG111_13, where the bottom of the map seems jagged. Everything else looks really good."
  - The screenshots, with the dispatcher's reading of each:
    1. `1-bg022_01-pit.png` (today left, proposal right): the round pit in the middle. The user expects it to be just purple inside, as it looked before (not as in "today"); both pictures show walls or pillars standing in it. The proposal's picture also shows tall separate columns at the sides and lattice bits at the feet of blocks.
    2. `2-unnamed-map-holes.png` (map and angle not named; find it): rectangles of sky through the body, pieces missing along the underside, loose bits hanging.
    3. `3-bg111_09-90.png`: a loose flat tile floating in the air under the map, and flaps or slivers along the underside.
    4. `4-bg111_09-270.png`: ground tiles with no thickness (a top with no sides under it), and a diagonal sliver of sky in a wall.
    5. No picture: `bg111_13`, "the bottom of the map seems jagged" (a suspicion).
  - Everything not flagged is accepted as it is in round 5: it must not get worse.
- 2026-12-06, the user, on the "no thickness" fault (relayed by the dispatcher during round 6): "you can tell the agent that one way to check is that for each side, the depth needs to be at least 1. unsure if there's a mathematical rule of check for the jagged edges though". Agent: added as the checker's depth check. "1" is taken as one cell (see "Round 6").
- 2026-12-06, agent: round 6 built as previews only. The pit is purple, the loose tile and the sliver are gone, and every block is at least one cell deep. On `bg111_13`, no jaggedness measure separates it from the accepted maps; the saw-teeth under its corners are gone. Page: https://claude.ai/artifact/9JfJAsfcU81P1tHt71yuZ8. Waiting for the user's review; what remains is listed in "Round 6".
- 2026-12-06, the user, on round 6: "I think it's good. Where it's jagged, I think it's by design, perhaps. I'll check myself. I've added screenshots where I found small texture gaps in the walls." Round 6 is accepted but for those gaps; the jagged bottom of `bg111_13` is left as it is (the user will look in the game). The seven screenshots, in `analysis/ticket34/r7/user-faults/` (crops of round 6's page, named by map and angle):
  - `bg111_11-270.png`, `bg111_01-270.png`, `bg111_02-270.png`, `bg111_03-270.png`, `bg111_05-90.png`, `bg111_07-90.png`, `bg111_10-270.png`.
  - The gaps are small patches of sky (yellow) showing through or between wall faces: narrow slots between two blocks, small squares inside a wall, notches at a wall's foot. The user marked none of them; the agent finds them in each picture.
  - Everything not flagged is accepted as it is in round 6: it must not get worse.
- 2026-12-06/07, dispatcher: round 7 (the small wall gaps on seven pictures) was cut off when the session ended. It wrote nothing in this ticket; its work files are in `analysis/ticket34/r7/` (gap check under `gaps/`, `gapr6/`). Round 8 takes over and covers those gaps too.
- 2026-12-07, the user, with five screenshots of `bg111_02` in the editor (today's generator), in `analysis/ticket34/r8/user/`: "look at the yellow selection at the end of the jagged peak! this is why it's jagged! a texture face block sometimes consists of 2 triangular shaped textures, as opposed to a traditional rectnagular texture covering the entire face. so what we need to do, is the following: 1. does each edge block (a block which appears at the edge of the top down view of the map (if its a square from the top down, all squares that make up the silhouette for it, or of them if the map is many disconnected islands), and for each of those - we need to check if the surrounding face exists or not. since we always want to be adding rather than subtracting, if an **edge block** has a side face that is much longer than the front face, then we need to extend the front face's texture to match the side face's one. after all for any front facing camera view, the only problem you could find is either a missing texture, or a jagged end. we know for the jagged ends to just add the other triangular face. you can tell the jagged ends are gone if you can draw a straight line connecting the entire bottom of the map and it hits all the bottom edges (As opposed to just the spike). from those screenshots - it already seems like we want the map blocks to all start at the same y (depth at the bottom, vertical bottom) at the same point. giving us a flat underneath base when all things connect. this is not a recipe for "therefore model your algorithm as such to follow these exact rules", just pointers."
  - The pictures: `1-bg111_02-editor-yellow-triangle.png` (the yellow outline at the foot of a spike: one face is a single triangle, its other half missing); `2-bg111_02-top-down-edge-marked.png` (top-down view, red line along the map's edge blocks); `3-bg111_02-jagged-bottom-marked.png` (red lines where a front face stops short of its side face); `4-bg111_02-front.png`, `5-bg111_02-turned.png` (the whole map).
  - The user also asked for this to be the only work: every other ticket and agent paused until it is settled, and a fresh agent to take it.
- 2026-12-07, agent: round 8 built as previews only (one proposal: a flat base per island, front faces filled to it with whole tiles, no rock points on the bottom row, closed behind the game's rock points). Round 6's gaps on the seven pictures and the `bg111_08` hole are closed. Page: https://claude.ai/artifact/95mgfD8sqk5G4ucX2kqENP. Waiting for the user's review; what remains is listed in "Round 8".
- 2026-12-07, the user, on round 8: "ok let's go with that and yes do as you recommend for the space. we will go with that depth for now, maybe later we can look at editing it ourselves in the make editor, to remove blocks etc". Round 8 is accepted, depth included. Next: build it into the mod and the editor, and test it in the game. Hand-editing the base in the editor is ticket 48. Space: the dispatcher deleted rounds 5–7's check renders, build scratch and generator outputs (`r5/chk,tmp,gen`, `r6/chk,tmp`, `r7/chk,clean,tmp,gen`). Sources, pages, `r6/gen` and the user's pictures stay.
- 2026-12-07, agent: round 8 built into the mod (default for floating maps, no switch) and the editor. The mod's generator gives round 8's output byte for byte on all 16 maps; only those 16 map files change. In the game, `bg111_02` and `bg111_05` are closed and flat-bottomed at the three turned Quarter Turns, 0° is stock, and Almorica is unchanged. A crash found on `bg111_05` (the game's frame allocator) is fixed. Page: https://claude.ai/artifact/KrmDsabnSZJ2jrSPs6ZBVR. Details under "Built into the mod". Waiting for the user's review; `bg111_12` is untested in the game.
- 2026-12-07, the user, on the build: "it's good". Accepted.
