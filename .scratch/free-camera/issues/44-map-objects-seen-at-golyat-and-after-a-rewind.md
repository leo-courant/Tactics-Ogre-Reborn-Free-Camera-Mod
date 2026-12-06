# 44: Map objects checked on Golyat's crates and after a Chariot rewind

**What to build:** Ticket 18's mirroring seen working on the objects it could not reach: Golyat's crates, barrel and sign, and the map objects after a Chariot Tarot rewind. Any fault found there fixed.

Asked by the user, 2026-12-06, when told Golyat had not been reached: "for the crates, cant you just progress the game?? find shortcuts to just skip battle or whatever."

**Blocked by:** none

**Status:** in progress (2026-12-06)

## Why

- Ticket 18 was checked at Almorica only (bushes, rocks, braziers). The user's original report was Golyat's crates (`analysis/harness/t16-review2-crates.png`).
- Ticket 18 found a second, frozen copy of the map objects, probably the Chariot Tarot's snapshot. After a rewind, bushes and rocks might show the wrong side until the next Quarter Turn. Not checkable where the Chariot isn't unlocked.

## How to get there

The user allows progressing the game and shortcuts. Whatever is quickest and leaves the user's saves safe:
- Earlier tickets reached Golyat (tickets 05, 13, 16): find out how from their notes (a New Game that is never saved was used for ticket 40's scene).
- Or progress from test save 001, winning or skipping battles; or a memory shortcut (ending a Battle, or loading another map) if one can be found with the memscan tools.
- **Saves:** before anything, copy the whole save folder to `analysis/ticket44/saves-backup/` and hash it. Only test save 001 may be loaded or overwritten on purpose. The game's autosave (`GAME-00000000.SAV`) may get overwritten by progressing: that is accepted with the backup in place, and said in the ticket. No other save is touched.

## Acceptance

- [ ] Golyat's crates, barrel and sign captured at 0°, 90°, 180° and 270° with the committed build: mirrored at 90° and 270°, as drawn at 0° and 180°, and how they look said plainly (a crate's open side and a sign have no back picture)
- [ ] If the Chariot Tarot can be reached: after a rewind on a turned view the map objects show the right side; if it can't be reached in reasonable time, said plainly with how far the game was progressed
- [ ] The way to reach these places written into `docs/testing.md`, so the next agent doesn't have to find it again
- [ ] Saves: the backup's hashes and the hashes afterwards, and which files changed and why
