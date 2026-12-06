# 18: Map objects turn with the camera

**What to build:** Crates, barrels, signs and other map objects look right at every Yaw Offset. Today they are flat pictures drawn for the Default View: they show the same face whatever the angle, so a crate looks pasted on once the map turns. Bushes and rocks suffer less, being roughly round.

Reported by the user on 2026-11-28 while reviewing ticket 16: "some assets are just static no matter the angle, such as the crates. it's less dramatic for the bushes but the crates look off." Screenshot: `analysis/harness/t16-review2-crates.png` (Golyat, turned).

**Blocked by:** none (can be studied with `tools/memscan/turn.py` and the offline tools)

**Status:** in progress (2026-12-06, option A)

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

## Next, once the user has chosen

- After the user's choice: build it into `mod/src` (A or B: the hook on `0x3a2610`, the prop vtable and set-direction patterns; for B also a skip in `facing.c`), with before/after captures.
- Golyat's crates, barrel and sign weren't seen in the game; with A they should mirror like the stand. Checking needs a save at Golyat the user allows.

## Options

1. **Mirror at odd Quarter Angles.** At 90° and 270° the two visible sides of a box swap left and right, so flipping the picture horizontally keeps a box's drawn edges on the turned grid. Cheap. Turns between Quarter Angles still show a cardboard cutout.
2. **Real boxes for box-like objects** (crate, barrel, sign base, brazier stand).
   - The picture shows the top and two sides as parallelograms. Unwarp each into a face texture and build a textured box at the object's cell, of the height the picture shows.
   - Hidden faces copy their opposite face, as 13 does.
   - Alpha keeps the crate's open slats.
   - Needs: where each object stands and how big it is, a way to draw the box (the game's map pipeline or the mod's own draw), and a rule for which objects are boxes.
3. **Leave organic objects as cutouts** (bushes, rocks, trees), possibly with option 1. Billboards are the usual look for foliage.

Likely shape: research first (draw path, positions, sizes), then option 1 for everything, then option 2 for the box-like objects.

## Acceptance (draft)

- [ ] On Golyat, the crates and barrels read as solid objects at 90°, 180°, 270° and while turning freely, shown before/after
- [ ] Bushes and rocks don't look worse than today at any angle
- [ ] Nothing changes at Yaw Offset 0
- [ ] No game data shipped

## Note (2026-11-28)

The user will finish Hidden Side textures by hand in an editor (ticket 19). This ticket is about map objects (sprites, not the map mesh), so it doesn't clash. If option 2 (real boxes) is chosen, the boxes' positions and textures could be set by hand in the editor instead of found by rules.

## Comments

- 2026-12-06, the user, triage, after the dispatcher explained ticket 34 and recommended ready-for-agent for 34 and 18: "ok do that for those then". Ready for an agent, previews first: nothing goes into the mod before the user has judged the previews.

- 2026-12-06, the user, on the preview and the dispatcher's recommendation (option A, and drop the 3D boxes): "go with recommendation". So: at 90° and 270° every map object is mirrored like the units; real 3D boxes (option 2) are dropped.
