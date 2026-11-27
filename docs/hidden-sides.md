# The battle maps seen from other sides

What the battle maps look like with the camera turned away from the stock view. Checked in ticket 05 (2026-11-27) on the stock Steam exe. **Verdict: caution.** From 0° to 90° of Yaw Offset, and at 315°, the maps hold up. From about 135° to 225° they don't, and on Almorica 270° doesn't either.

Captures are in `analysis/harness/` (gitignored): stills `m2-*` (Golyat) and `m3f-*` (Almorica, Far zoom), full-turn clips `m2-spin.mp4` and `m3-spin.mp4`. The review page built from them is `analysis/t05-preview/index.html`.

## How it was checked

The camera object from [camera-code.md](camera-code.md) was turned about its look-at target with `tools/memscan/turn.py`. The script writes the eye (in all three eye slots, so no chase mode starts), the up vector and the forward vector, and keeps the eye's distance. That's the turn ADR 0002 picks for the mod, so sprites, the cursor and the keep-cursor-on-screen code see the same turned view the mod will produce. The ticket had suggested rotating the view in the Direct3D 11 shader constants. That would have left the sprite billboards facing the stock camera, so the sprites would have looked wrong for a reason the mod won't have.

`turn.py yaw DEG` turns to one angle and `turn.py spin A B SECS` turns smoothly, for clips. Hold a still angle with `spin A A SECS` rather than a single `yaw`. If the cursor ends up off-screen in the turned view, the game recentres on it, and a single write is then overtaken.

## Maps covered

| Map | How it was reached | Zoom |
|---|---|---|
| Golyat, the prologue Battle | New Game, not saved | Default |
| The gates of Almorica Castle | Test save 001 | Far, also Near |
| Golyat interior (story scene) | New Game | Couldn't be turned (below) |

A third Battle map needs Almorica to be won first. The Almorica stronghold's second battlefield is still locked at the test save.

## Results by angle

Yaw Offset is measured as in `turn.py`. Positive turns the eye from the stock (+x, +z) quadrant toward (+x, −z).

| Yaw | Golyat | Almorica gates |
|---|---|---|
| 45° | Clean. The grid lines up with the screen. | Clean. The castle is face-on. |
| 90° | Clean. The sides of the houses are textured. | Clean, except a few step risers in flat olive with no texture. |
| 135° | Flawed. The backs of the houses are long roof slopes. The west edge has no side wall. | Flawed. The castle walls show as thin slabs. |
| 180° | Flawed. The map's edges have no side walls. A unit behind a crate is hidden. | Broken. Only the castle's wall-tops draw. The steps lose their risers, so the terrain reads as flat tiles with gaps. |
| 225° | Flawed. The houses read as blue roof blocks. | Broken, as at 180°. |
| 270° | Clean. | Broken. The castle shows as pillars and floating wall-tops. |
| 315° | Clean. | Clean. |

## Findings

- **Faces the stock camera never sees are often missing.** Most of the steps, cliffs and building walls facing away from the stock camera don't draw from behind. The castle walls at Almorica are façades with nothing behind them. Some hidden-side faces do exist but are a flat, untextured colour (seen at 90°). Ticket 12 answered whether they were never modelled or are dropped by back-face culling: the maps have no −x/−z faces at all, and only the castle walls come back with culling off ([battle-maps.md](battle-maps.md)). The "Almorica gates" map is `bg003_01_c0_t00`, Golyat is `bg000_01_c1_t00`.
- **Ground, water and props hold up from every side.** Top faces always draw. Trees and rocks are 3D and look right at all angles.
- **Unit sprites survive.** They stay upright and face the camera at every angle. The move-range highlight, cursor bracket and unit markers sit on the turned terrain. This check didn't cover whether units show the right facing frame; ticket 06 does.
- **See-through effect: not observed.** The exe has `silhouette` and `occlusion` shaders and a `ModelOcclusionRenderer`, so the game probably outlines units hidden behind scenery. No outline showed in any capture, stock or turned. At 180° on Golyat, a unit behind a crate was simply hidden. Still open.
- **The backdrop doesn't turn.** Beyond the map's edge the game draws a blurred painting of the surroundings, fixed to the screen. It is blurred enough that the mismatch barely shows.
- **Story scenes use another camera.** In the dialogue scenes (the Golyat interior and outdoor scenes, and the guests' tutorial lines at Almorica), writing the battle camera object changed nothing. The global view matrix (RVA `0xce1af0`) still showed the stock direction with the eye 50 units out. Their view is built somewhere else (perhaps `0x411520`, the look-at not yet examined). That matters for ticket 07.
- **The game reacts to the turned view as ADR 0002 expects.** With the cursor off-screen in the turned view, the game's keep-cursor-on-screen code recentred the camera on it.

## Decision (2026-11-27)

The user decided that **every Yaw Offset must look solid**: the maps' Hidden Sides get the faces and textures they lack. Limiting the turning range, or calling the back views a cutaway, is rejected. Filling the Hidden Sides is central to the project, not a side issue. Tickets 12 (how maps are built and drawn), 13 (terrain) and 14 (structures) carry it.

The mod ships no game data (ADR 0001), so the new faces have to be built at runtime from what the game has loaded.

Until 13 and 14 land, views past about 135° will look as described above. That is expected, not a sign that the camera hook is wrong. Ticket 13 now fills the terrain's Hidden Sides ([hidden-sides-build.md](hidden-sides-build.md)).
