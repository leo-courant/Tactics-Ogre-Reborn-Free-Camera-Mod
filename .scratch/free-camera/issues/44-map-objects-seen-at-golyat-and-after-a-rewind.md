# 44: Map objects checked on Golyat's crates and after a Chariot rewind

**What to build:** Ticket 18's mirroring seen working on the objects it could not reach: Golyat's crates, barrel and sign, and the map objects after a Chariot Tarot rewind. Any fault found there fixed.

Asked by the user, 2026-12-06, when told Golyat had not been reached: "for the crates, cant you just progress the game?? find shortcuts to just skip battle or whatever."

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## Why

- Ticket 18 was checked at Almorica only (bushes, rocks, braziers). The user's original report was Golyat's crates (`analysis/harness/t16-review2-crates.png`).
- Ticket 18 found a second, frozen copy of the map objects, probably the Chariot Tarot's snapshot. After a rewind, bushes and rocks might show the wrong side until the next Quarter Turn. Not checkable where the Chariot isn't unlocked.

## How to get there

The user allows progressing the game and shortcuts. Whatever is quickest and leaves the user's saves safe:
- Earlier tickets reached Golyat (tickets 05, 13, 16): find out how from their notes (a New Game that is never saved was used for ticket 40's scene).
- Or progress from test save 001, winning or skipping battles; or a memory shortcut (ending a Battle, or loading another map) if one can be found with the memscan tools.
- **Saves:** before anything, copy the whole save folder to `analysis/ticket44/saves-backup/` and hash it. Only test save 001 may be loaded or overwritten on purpose. The game's autosave (`GAME-00000000.SAV`) may get overwritten by progressing: that is accepted with the backup in place, and said in the ticket. No other save is touched.

## Findings (2026-12-06, agent)

Written as found.

- **Saves backed up first:** the whole save folder copied to `analysis/ticket44/saves-backup/`, hashes in `analysis/ticket44/saves-before.sha256` (`GAME-00000000` `829987ca…`, `GAME-00000001` `44fee0de…`, `GAME-00000002` `de334e17…`, `SYSTEM-00000000` `d5a4bb66…`, `config.ini` `178fedee…`; the four `.SAV` the same as ticket 18's).
- **Build:** the committed source (HEAD, `git archive` into `analysis/ticket44/head/`) builds to sha256 `4bb1a3dd…`, the same bytes as ticket 18's checked build. Only `dinput8.dll` installed (no painted tiles folder): the map objects don't depend on it.
- **Route to Golyat:** tickets 05, 13, 16 and 40 all used a New Game that is never saved; Golyat's Battle is the prologue's, before save 001. Chosen here too: it loads no save and writes none.
  - Steps (about 3 minutes): title, `up`, `a` (New Game); about 45 presses of `a` 1.5 s apart through the opening text and the tarot questions; the opening credits run over Golyat at night: `start`, `a` skips them; "Chapter I" card; the scene in the ruined house and the one on Golyat's quay: `start`, `a` each; the "Target: Lanselot" banner: `a`; then `a` through the tutorial boxes until Denam's turn (the presses end up in Move: `b` backs out to the command ring, `b` again for the free cursor). It is Chapter I's first Battle, Denam's turn 1/8, Awaiting Input.
- **What Golyat's Battle places: 16 bushes and 5 crates, no barrel and no sign.** The map pack `bg000_01_c1_t00` holds four map object pictures (ids 5 bush, 9 crate, 10 barrel, 30 sign), but the Battle's draw list has 21 map objects (vtable `0x688ce0`, all in sprite bank slot 14), and the byte at object `+0x146` names their picture: `05` on 16, `09` on 5 (`analysis/ticket44/objdump.py`, read-only). The crates stand at cells (9, 0) and (9, 2) by Denam's start, and (2, 11), (3, 11), (2, 12) in the group of three by the water. A barrel stood beside a crate in the opening credits' night scene on this map, which is a story scene, not a Battle: the camera can't be turned there.
- **Same two sets as at Almorica:** a live set of 21 and a copy of 21 (at `0x1791df80` and `0x1795db00` this run). At 270° (first Quarter Turn, `T`): live set 21/21 mirrored, the copy 0/21; log `map objects: 21 made to look their facing up again`.
- **The crates mirror like the bushes, at every Quarter Angle** (committed build, Denam's turn 1, free cursor, muted; every reading in `analysis/ticket44/checks.log`, captures 1920×1080 in `analysis/harness/`):
  - Three framings, each at 0°, 270°, 180°, 90° (keyboard `T` three times, then back): the whole map from Denam (`t44-w-*`), close by Denam's two crates at (9, 0) and (9, 2) (`t44-z-*`), close by the group of three at (2, 11), (3, 11), (2, 12) (`t44-c-*`). Live set: 21/21 mirrored at 90° and 270°, 0/21 at 0° and 180°, each time; one `map objects: 21 made ...` line per turn.
  - Before/after at the same view: at 90°, the flip bytes written back to 0 (`analysis/ticket44/setflip.py`, the look before ticket 18) and captured again (`t44-zbefore-090.png` against `t44-z-090.png`). Unmirrored, the crate's bright side faces screen right while the map's lit faces are on the left; mirrored, they agree.
  - **How a crate looks.** The picture is an open slatted box drawn from one corner: top, a left side with a gap between its slats and a closed right side, lit from the right. At 0° and 180° it is that picture; at 90° and 270° its mirror (gap on the right, lit from the left). So a crate always shows the same two sides to the camera: at 180° it is not its back that shows but the same front again, as a single picture allows. At rest at a Quarter Angle its outline sits on its cell either way.
  - At 180° the group of three is hidden behind the high ground in front of it (only the cursor's corner shows): terrain, not a missing sprite.
- **Going on toward the Chariot Tarot** (same New Game, never saved by hand): Golyat's Battle ended by script after Denam moved toward Lanselot and waited; `start`, `a` skips the first scene after it, the second can't be skipped (`a` through it); "1. I would"; world map; Almorica Castle. **Travelling on the world map autosaved:** at 17:48 `GAME-00000000.SAV` (the game's autosave, accepted by this ticket) and `SYSTEM-00000000.SAV` changed (`analysis/ticket44/saves-after-worldmap.txt`); 001 and 002 unchanged. Both are in the backup.
- **The Chariot Tarot isn't usable at Golyat:** a quick LT tap reached the game (log `camera mode: off; tap (83 ms) passed to the game`) and nothing opened, as at Almorica from save 001.
- **Nor at the Gates of Almorica** (this New Game, Denam's turn 3): the LT tap reached the game (`18:00:16.958 camera mode: off; tap (83 ms) passed to the game`), nothing opened. So it unlocks after the Gates at the earliest.
- **Stopped there: the Chariot Tarot is too far for now.** Winning the Gates means playing it through. With Denam ending his turn each round and `a` through the guest knights' tutorial lines and the AI turns (fast-forward on), one round took about 3 minutes; after 2 rounds the Battle was far from over. No shortcut was found: Bapal's 391 HP isn't stored as a plain pair of numbers near the 90 unit objects (vtable `0x687e58`), and the pairs found elsewhere are lookup tables (`analysis/ticket44/findhp.py`, `units.py`, read-only). Whether the Chariot Tarot opens right after the Gates, or later in Chapter I, is not known. **The rewind was not checked.** The risk named in ticket 18 stands: if a rewind copies the frozen set back, the single-frame map objects may show the snapshot's facing until the next Quarter Turn.
- **Side note (not this ticket):** the game's blue hand with its "AT" label, which stands over Denam's raised crate at Golyat, is drawn over it at 0° and 180° but about a cell to its side at 90° and 270° (`t44-cz-z-270.png`, `t44-cz-z-090.png` in `analysis/harness/`); crates and units stay on their cells. That marker looks unplaced for the turned view. A possible new ticket.
- **Game stopped** with `tor.sh stop` during the Gates Battle (a Battle can't save, so nothing was written). `dinput8.dll` removed from the game folder; `tor-free-camera.ini` there was unchanged, and the log there was put back to the one found before this session (`analysis/ticket44/game-log-before.log`; this session's log is `analysis/ticket44/run1-mod.log`).

## Checks (2026-12-06)

- Build: committed `HEAD` source, `build/dinput8.dll` sha256 `4bb1a3dda0811a508248993dc1e6d56870554ef13b1b19c6019ed0987a2d67d5` (same as ticket 18's).
- Golyat, live set of map objects at each Quarter Angle, three framings: 21/21 mirrored at 90° and 270°, 0/21 at 0° and 180°, 15 readings, all in `analysis/ticket44/checks.log`; log `map objects: 21 made to look their facing up again` at every turn, within 1 ms of `facing: units shown turned by N quarter turns`.
- No barrel or sign in the Battle (object `+0x146`: 16 × `05`, 5 × `09`).
- Saves (hashes before: `analysis/ticket44/saves-before.sha256`; after: `analysis/ticket44/saves-after.txt`):
  - `GAME-00000001.SAV` (test save) `44fee0de…`, `GAME-00000002.SAV` `de334e17…`, `config.ini` `178fedee…`: unchanged. No save was loaded, none made by hand.
  - `GAME-00000000.SAV` (the game's autosave) `829987ca…` → `395bae70…` and `SYSTEM-00000000.SAV` `d5a4bb66…` → `0df0c49e…`, both at 17:48: the autosave when travelling on the world map from Golyat to Almorica Castle. The originals are in `analysis/ticket44/saves-backup/` and were **not** put back (that would be a second write into the Steam Cloud folder; the user decides).
  - One in-battle option was touched by a stray press (HP Bars: On, Element) and cycled back to Off, where it was.

## Pictures

- Preview: https://claude.ai/artifact/9UwEvts4qd5G6CPFpxmmni (source `analysis/ticket44/preview/index.html`, pictures in `analysis/ticket44/preview/img/`): before/after at 90°, close-ups of Denam's two crates and of the group of three at the four Quarter Angles, and the whole screen at each.
- Full-size captures (gitignored) in `analysis/harness/`: `t44-z-{000,090,180,270}.png` (by Denam, closest zoom), `t44-zbefore-090.png` (90°, mirroring written off), `t44-c-*.png` (the group of three), `t44-w-*.png` (zoomed out), crops `t44-cz-*.png` and `t44-cc-*.png`; the Chariot tries `t44-lt.png` (Golyat) and `t44-lt2.png` (Gates).

## Left for later (not this ticket)

- The Chariot Tarot rewind check: needs a save where the Chariot Tarot is unlocked (from the user's own play, or a long agent session through the Gates of Almorica and on).
- The "AT" hand marker off its cell at 90° and 270° (side note above).

## Acceptance

- [x] Golyat's crates, barrel and sign captured at 0°, 90°, 180° and 270° with the committed build: mirrored at 90° and 270°, as drawn at 0° and 180°, and how they look said plainly (a crate's open side and a sign have no back picture). Crates only: the Battle places no barrel and no sign
- [x] If the Chariot Tarot can be reached: after a rewind on a turned view the map objects show the right side; if it can't be reached in reasonable time, said plainly with how far the game was progressed. Not reached: locked at Golyat and at the Gates of Almorica (turn 3); stopped there
- [x] The way to reach these places written into `docs/testing.md`, so the next agent doesn't have to find it again
- [x] Saves: the backup's hashes and the hashes afterwards, and which files changed and why

## Comments

- 2026-12-06, the user, after the dispatcher listed ticket 44 first among what waited: "its good". Read as accepting ticket 44 (the crates). The Chariot rewind check stays undone; the two questions (restore the autosave, a save with the Chariot unlocked) were not answered.
