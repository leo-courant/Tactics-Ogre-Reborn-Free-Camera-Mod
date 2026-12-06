# 18: Map objects turn with the camera

**What to build:** Crates, barrels, signs and other map objects look right at every Yaw Offset. Today they are flat pictures drawn for the Default View: they show the same face whatever the angle, so a crate looks pasted on once the map turns. Bushes and rocks suffer less, being roughly round.

Reported by the user on 2026-11-28 while reviewing ticket 16: "some assets are just static no matter the angle, such as the crates. it's less dramatic for the bushes but the crates look off." Screenshot: `analysis/harness/t16-review2-crates.png` (Golyat, turned).

**Blocked by:** none (can be studied with `tools/memscan/turn.py` and the offline tools)

**Status:** done (2026-12-06), accepted by the user

## What is known

- **They are not in the map mesh.** The offline renderer, which draws only the mesh, shows no crates or bushes.
- **Each object is one pre-drawn isometric picture.** Every map pack holds a 128×128 BC7 texture per numbered map object (`Mapobj05`, `Mapobj09`, …, docs/battle-maps.md).
  - Golyat: a bush, the crate, a barrel and a sign.
  - Almorica: a bush, a rock and a brazier stand, plus two 1024×256 strips of 8 torch-flame frames.
  - Picture: `analysis/harness/t16-map-objects.png`.
  - One picture per object, so there is no other side to show.
- **How they are drawn is half known.**
  - The map render function draws "the map objects first (records at its `+0xbd70`, 0x120 bytes each)" (docs/battle-maps.md).
  - Ticket 15 found "sprite props such as bushes and rocks" in the units' depth-sorted draw list (docs/camera-code.md). Which path the crates take, and whether as camera-facing quads, is to be confirmed.
  - Their geometry may be in `bg_common.dat` (not decoded).

## Findings (2026-12-06, agent, after ticket 38)

Written as found. Addresses are RVAs of the analysis copy.

- **The map render function's `+0xbd70` records are not the map objects.** `0x37cf30` walks them (count at `+0xbd18`, 0x120 bytes each) in four passes, each binding a target (`+0xe0`, `+0x88`, `+0x110`, `+0xf0`), drawing a list of quads (24-byte entries at `+0x8`..`+0x10`, 6 vertices each) and clearing a dirty flag at `+0x78`. That is an offscreen texture pass (probably the map's blended texture layers), not a scene draw. docs/battle-maps.md's "map objects first" was a guess.
- **The map objects are sprites, drawn like units.** At Almorica (save 001, the Gates of Almorica), the battle's draw-list manager (`[battle + 0x1b40]`, an array of object pointers, count at `+0x7c0`; queued each frame by `0x3a2610` from `0x35fcc0`) holds 15 units (vtable `0x687e58`) and **30 active props, vtable `0x688ce0`**: 28 bushes and rocks, 2 braziers. Each prop has its position at `+0x20` (cell centre, e.g. (3.5, 4.49, 0.5)) and a sprite at `+0x40` like a unit's: a pointer to a slot of the sprite bank (`0xd69dd0`), direction at `+0x0c` (0 for every prop), flip at `+0x1e`, x offset at `+0x20` (0). So they are camera-facing quads built by the same quad builders as units (camera-code.md, Unit placement).
- **Their sprite data already says "mirror at directions 1 and 3".** The bushes and rocks share bank slot 14 (an SAS3 file with 2 animations), the braziers slot 18 (1 animation, 8 frames). Each direction table reads, per animation: dir 0 = sequence S, dir 1 = S mirrored, dir 2 = S, dir 3 = S mirrored. One picture, so the game's own data gives a prop placed facing 1 or 3 the mirrored picture.
- **ADR 0004 already permutes those tables, but only animated props pick it up.** At 270° (q = 3) the live tables read dir 0 = S mirrored. The braziers, whose flame animates, show it: flip = 1 at 270°. The bushes and rocks have a single keyframe that never ends (`+0x0a` = `ffff`), so they never re-read the table: flip stays 0. **Today, at 90° and 270°, Almorica's braziers are mirrored and its bushes and rocks are not.** (ADR 0004 said "every sprite bank is turned ... not checked yet": checked now.)
- **Lighting decides which is right at 90° and 270°.** The pictures are lit from the screen right (in the Default View the map's down-right faces, +x, are the bright ones too). At 90° and 270° the map's bright faces are on the screen left: there the down-left faces are the original +x faces and the down-right ones are Hidden Sides copied from the darker +z faces. A mirrored prop is lit from the left, like the map; an unmirrored one is lit from the wrong side. At 0° and 180° no prop needs mirroring.
- **The turn itself.** During the 0.3 s Quarter Turn a prop is a flat upright cut-out facing the camera (it is a billboard), and with option A it switches to the mirrored picture 5° past halfway, with the units (`analysis/ticket18/turn-optA.mp4`, frames 30 and 31).
- **Golyat was not reachable.** Its prologue Battle is before save 001, and the only save at Golyat is the game's autosave, which isn't ours to load. Going there on the world map would rewrite that autosave, so it wasn't tried. The crates, barrel and sign were not seen in the game; that they are the same kind of single-keyframe prop is likely (same vtable path, same 128×128 `Mapobj` textures) but unchecked. Almorica's unlit brazier stand is the box-like stand-in.
- **The props' SAS3 data isn't in the map pack** (`bg000_01`, `bg003_01` hold only the `Mapobj` textures) nor in `bg_common.dat`. Where it comes from wasn't followed.
- **Prototype** (`analysis/ticket18/src/props_t18.c`, a private build of the mod plus one file; `dinput8-t18.dll`): it hooks the draw-list queue `0x3a2610` (entry, 5 bytes; rcx = the manager), finds the prop vtable through the prop constructor `0x35dd70` and the sprite's set-direction `0x2e0cd0` (= SetAnimation `0x2e2820` with the sprite's own animation), each by a pattern that matches once. A marker `TORFC-T18-PROPS` switches mode at run time (`analysis/ticket18/mode.py`): 0 = today, 1 = option A (when the quarter turn changes, every prop's animation is re-applied, so each shows its turned table entry at once), 2 = option B (the props' bank slots are left out of ADR 0004's permutation, then re-applied: every prop shows its stock picture at every angle). All 30 props re-applied on each change (log `analysis/ticket18/proto-run.log`).
- **Captured** (save 001, Gates of Almorica, Denam's first turn, muted, 1920×1080), each mode at 0°, 90°, 180°, 270°, in three framings: `analysis/harness/t18-{today,optA,optB}-NNN.png` (by the gate: braziers, stand, bushes, rocks; at 180° and 270° the castle hides them), `t18-{today,optA,optB}B-NNN.png` (bushes and rocks by the stand; 270° hidden by the castle), `t18-{today,optA,optB}C-NNN.png` (a rock and two bushes by the bridge, visible at all four). Saves hashed before and after: unchanged.
- **Results.** At 0° and 180° the three modes look the same. At 90° and 270°: today, the braziers are mirrored and the bushes, rocks and the unlit stand aren't; option A mirrors all of them; option B none.
- **Writing the flip byte mirrors a static prop in place.** With props at x offset 0, setting `+0x1e` = 1 on slot 14's props at 270° drew every bush and rock mirrored on the same spot, the next frame (`analysis/ticket18/props.py`, `analysis/harness/t18-poke-270-flip.png`).
- **Option 2 (real boxes) wasn't prototyped.** At a Quarter Angle the map is seen from a corner exactly as in the Default View, so a picture of a box drawn for that view already lines up with the grid at rest (mirrored or not, its outline is the same). The user's crate screenshot was taken between Quarter Angles, in the Free Turn. Real boxes would only change the 0.3 s turn and the backs of asymmetric objects (which would still be invented), at a large cost.

## Preview (2026-12-06)

https://claude.ai/artifact/2ess8zaUZmw8qkjkWphMyR (source `analysis/ticket18/preview/index.html`, pictures in `analysis/ticket18/preview/img/`, clip `analysis/ticket18/preview/turn-optA.mp4`). It shows today, option A (mirror every map object at 90° and 270°) and option B (never mirror) at the four Quarter Angles, with close-ups of a rock, the unlit stand, a brazier and a group of bushes, and two frames mid-turn.

**The question for the user:** at 90° and 270°, should every map object be mirrored like the units (A, recommended: it matches the map's lighting and the game's own facing data, about 60 lines and one hook), never mirrored (B), or left as today (animated braziers mirrored, single-frame bushes, rocks and stands not)? And can option 2 (real 3D boxes) be dropped, since at rest a box picture already lines up with the grid at the four Quarter Angles?

## Checks (2026-12-06)

- Test save 001 only, highlighted on the load list before each load (`analysis/harness/t18-loadlist.png`, `t18-p-loadlist.png`); saves hashed before and after: unchanged (`analysis/ticket18/saves-before.sha256`). Game muted, stopped at the end; `dinput8.dll` removed from the game folder. `build/dinput8.dll` and `mod/src/` untouched (the prototype was built from a copy into `analysis/ticket18/`).
- Every prototype pattern matched once, at the analysis copy's RVA (`analysis/ticket18/proto-run.log`).
- At 0° the three modes draw the props identically (crops in the preview); the prototype re-applied all 30 props on each quarter change.

## Built (2026-12-06, agent, option A)

- **Code:** `mod/src/map_objects.c` (new, commit `1e604d9`). It hooks the draw-list queue `0x3a2610` (entry, 5 bytes) and finds the map object vtable (through the constructor `0x35dd70`) and the sprite's set-direction `0x2e0cd0` by pattern; each pattern matches once in the analysis copy (`0x3a2610`, `0x35dd70`, `0x2e0cd0`) and in the game (log). `facing.c` now counts its table rewrites (`facing_table_writes()`). Whenever the count changes (a quarter change, or a table the game reloaded and the mod turned again), every active map object of the queued manager gets its animation set again, so it shows its turned table entry from that frame on. Units are left to pick theirs up at their next keyframe, as before. The prototype's modes, its marker and option B's skip mask are not carried over.
- **Log line**, at each table rewrite: `map objects: 30 made to look their facing up again`, right after `facing: units shown turned by N quarter turns`.
- **Two sets of map objects in memory.** A scan for the vtable finds 60 at Almorica: the live 30 the manager queues, and a frozen copy of them that changes only at End Turn (it took the live set's flips then: 30 of 30 mirrored, braziers too, while the view had gone back to 0°). Likely the Chariot Tarot's turn snapshot. The mod touches only the live set. Unchecked risk: if a Chariot Tarot rewind copies a snapshot back as is, single-frame map objects could show the facing of the angle the snapshot was taken at until the next Quarter Turn. The Chariot Tarot isn't unlocked at save 001.
- **Dry run** (a first build, same code but for the log line's wording; save 001 checked highlighted, `analysis/harness/t18b-loadlist.png`): at Almorica, live set 30/30 mirrored at 90° and 270°, 0/30 at 0° and 180°; after Reset Camera 0/30; at 90°, a Bird's-eye step and back: 30/30, no crash; at End Turn 30/30, then 0/30 while the Battle shows another unit's turn from the unturned camera (as the units are). Read with `analysis/ticket18/flips.py` (read-only: each map object's sprite flip byte).

## Checks of the committed build (2026-12-06, `1e604d9`, `build/dinput8.dll` sha256 `4bb1a3dd…`)

Save 001, highlighted before the load (`analysis/harness/t18c-loadlist.png`), the Gates of Almorica, Denam's first turn, muted. Numbers are the live set of 30 map objects (28 bushes and rocks in bank slot 14, 2 braziers in slot 18); every line is in `analysis/ticket18/checks.log`.

- **Yaw Offset 0 changes nothing.** Before any turn: 0/30 mirrored, and the log has no `map objects:` line past the install line (the mod hasn't touched one).
- **Each Quarter Angle** (R four times, captures `analysis/harness/t18c-000.png`, `t18c-090.png`, `t18c-180.png`, `t18c-270.png`): 30/30 mirrored at 90° and 270°, 0/30 at 180° and back at 0°.
- **Right after a turn, all at once.** Polling the 30 flip bytes every millisecond (`analysis/ticket18/watch_flips.py`, read-only), all 30 change together at the moment of `facing: units shown turned by N quarter turns`, within 2 ms of it, half-way through the 0.3 s turn: e.g. 90°: `17:08:26.179 map objects: 30 made to look their facing up again`, `17:08:26.180 30/30 mirrored`. The 28 bushes and rocks never step their animation, so that is the mod's doing, not an animation step. Clip: `analysis/ticket18/turn-090.mp4`.
- **Reset Camera** (F) at 90°: 0/30 mirrored, log `map objects: 30 made ...` with `facing: units shown turned by 0`.
- **Bird's-eye step and back at 90°** (right stick left, then right): 30/30 mirrored the whole time (no change in 9 s of polling), no crash. Side note, not this ticket's: after panning to the gate, the Bird's-eye View showed only the backdrop (`analysis/harness/t18c-bird.png`); the log says `ground: the game moved a turned camera (90 degrees): pivot back to the target`. Back in the Default View the map was there again (`t18c-birdback.png`).
- **Across unit turn changes.** At 90°, End Turn, then the guest knights' turns (100 s of polling, `analysis/ticket18/watch-turnchange.log`): the map objects switch with every `facing: units shown turned by N` line, within 2 ms: mirrored while the frame comes from the turned battle camera, not while the game shows an action from its own unturned camera, exactly as the units do. On Denam's second turn, the view back at 90°: 30/30 (`analysis/harness/t18c-turn2-090.png`).
- **After a reload of the Battle.** Exit Game from the System Menu (not Return to Title, which quick-saves), a new start, save 001 again (highlighted, `analysis/harness/t18d-loadlist.png`), the Battle again: 0/30 at 0°; T once (270°): 30/30. By the gate at all four angles (`analysis/harness/t18d-gate-000.png` ... `t18d-gate-270.png`): 30/30 at 90°, 0/30 back at 0°.
- **Units' facings unchanged** (ADR 0004): the log still says `facing: units shown turned by N quarter turns` at each change, and the code only reads facing.c's new counter; `map_objects.c` re-applies objects with the map object vtable only. Denam at the four angles: `analysis/ticket18/final/units-denam.png` (each Quarter Angle shows the next of his four facings, standing on his cell).
- **Saves** hashed before and after both sessions: unchanged (`analysis/ticket18/saves-before-build.sha256`). Game muted, stopped at the end, `dinput8.dll` removed from the game folder. Mod logs kept: `analysis/ticket18/run1-mod.log`, `run2-mod.log`.

## Preview of the build (2026-12-06)

https://claude.ai/artifact/Ji3wauUMoHSYxd8op3cNL1 (source `analysis/ticket18/final/index.html`, pictures beside it). Captures of the committed build: the rock by the bridge at the four Quarter Angles before and now, the unlit stand and a group of rocks and bushes at 90° before and now, the whole screen at the bridge and by the gate at the four Quarter Angles, and two frames in a row of the turn to 90° where everything switches.

## Docs

`docs/camera-code.md` (Map objects: the frozen copy, what the mod does; three byte patterns), `docs/mod.md` (log lines, the hook table), ADR 0004 (a section on map objects, with never-mirroring and real 3D boxes as rejected options), `GLOSSARY.md` (Map Object).

## Left for later (not this ticket)

- Golyat's crates, barrel and sign weren't seen in the game; they should mirror like the stand. Checking needs a save at Golyat the user allows.
- The Chariot Tarot's rewind (see "Two sets of map objects" above): a check once a save with it unlocked exists.
- The empty Bird's-eye View after a pan to the map's edge at 90° (Checks above) looks like the left-stick pan's or the ground pivot's; worth a look in ticket 22 or a new ticket.

## Options

1. **Mirror at odd Quarter Angles.** At 90° and 270° the two visible sides of a box swap left and right, so flipping the picture horizontally keeps a box's drawn edges on the turned grid. Cheap. Turns between Quarter Angles still show a cardboard cutout.
2. **Real boxes for box-like objects** (crate, barrel, sign base, brazier stand).
   - The picture shows the top and two sides as parallelograms. Unwarp each into a face texture and build a textured box at the object's cell, of the height the picture shows.
   - Hidden faces copy their opposite face, as 13 does.
   - Alpha keeps the crate's open slats.
   - Needs: where each object stands and how big it is, a way to draw the box (the game's map pipeline or the mod's own draw), and a rule for which objects are boxes.
3. **Leave organic objects as cutouts** (bushes, rocks, trees), possibly with option 1. Billboards are the usual look for foliage.

Likely shape: research first (draw path, positions, sizes), then option 1 for everything, then option 2 for the box-like objects.

## Acceptance

- [ ] On Golyat, the crates and barrels read as solid objects at 90°, 180°, 270° and while turning freely, shown before/after. Superseded by the user's choice (option A, 3D boxes dropped, no Free Turn since ticket 38): every map object mirrored at 90° and 270°, checked at Almorica; Golyat unreached.
- [x] Bushes and rocks don't look worse than today at any angle (mirrored at 90° and 270°, lit from the map's side)
- [x] Nothing changes at Yaw Offset 0
- [x] No game data shipped

## Note (2026-11-28)

The user will finish Hidden Side textures by hand in an editor (ticket 19). This ticket is about map objects (sprites, not the map mesh), so it doesn't clash. If option 2 (real boxes) is chosen, the boxes' positions and textures could be set by hand in the editor instead of found by rules.

## Comments

- 2026-12-06, the user, triage, after the dispatcher explained ticket 34 and recommended ready-for-agent for 34 and 18: "ok do that for those then". Ready for an agent, previews first: nothing goes into the mod before the user has judged the previews.

- 2026-12-06, the user, on the preview and the dispatcher's recommendation (option A, and drop the 3D boxes): "go with recommendation". So: at 90° and 270° every map object is mirrored like the units; real 3D boxes (option 2) are dropped.

- 2026-12-06, the user: "18 is good." Accepted. On the crates not reached: "for the crates, cant you just progress the game?? find shortcuts to just skip battle or whatever." That is ticket 44.
