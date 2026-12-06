# 45: The "AT" hand marker stands off its place at 90° and 270°

**What to build:** The game's blue hand with its "AT" label stands over the same thing at every Quarter Angle.

Found by the agent on ticket 44 (2026-12-06), in passing.

**Blocked by:** none

**Status:** done (2026-12-06), accepted by the user

## What happens

- Golyat's Battle (a New Game, `docs/testing.md`, "To Golyat's Battle"), Denam's turn. At 0° and 180° the hand is drawn over its spot. At 90° and 270° it is about a cell to the side: at 270° it hangs in the air beside the crate with nothing under it.
- Pictures: `analysis/harness/t44-cz-z-090.png`, `t44-cz-z-270.png` (and the 0° and 180° ones beside them).
- Crates and units stay on their cells at every angle, so it is the marker's own placement.
- Not known: what the marker is anchored to (the acting unit, its cell, a height above it), whether Almorica shows the same, and whether other floating markers (damage numbers, status icons, the cursor's height label) share it. Ticket 15 placed the unit sprites for a turned view; this marker may be drawn by another path that ticket didn't cover.

## Acceptance (draft)

- [x] At 0°, 90°, 180° and 270° the hand and "AT" label stand over the acting unit as in the stock view. They always stood in place (measured, below); the hand was mirrored at 90° and 270° and now isn't
- [x] Other markers drawn the same way are checked and listed: the AT label (fine), the red hand in Move (the same sprite, fixed with it), an unidentified sprite at `0xd6adc0` (left as is). Damage numbers, status icons and the height label not reached
- [x] Nothing changes at Yaw Offset 0: at q = 0 every slot, the hand's included, gets the original table as before; the 0° readings are the same before and after

## Findings (2026-12-06, agent)

- **Two markers, not one.** The blue hand points at the **cursor's** cell; the "AT" label (with its small arrow) marks the **acting unit**. On Denam's turn with the cursor on him they stack, so they look like one marker. At Golyat (ticket 44's pictures) the camera centres on Denam and the hand stood straight above him at every angle: over the raised crate at 0° only because the crate is behind him on screen; at 270° Denam is hidden behind the house, which is why the hand seemed to "hang in the air" (`t44-z-270.png`: the cursor box shows through the roof right under it).
- **Placement measured, and right at every Quarter Angle** (Gates of Almorica from save 001, committed build, cursor on Warren two cells from Denam so the hand is off the pivot). Scripts in `analysis/ticket45/`: `proj.py` reads the frame's matrix (`0xce1bf0`, the turned one) and the units' positions (unit `+0x20`) and projects them; `match.py` finds each marker in the 1920x1080 capture by a masked template match (the hand's own pixels only, plain and mirrored) and gives its point (fingertip, arrow tip) against its anchor's projection. Readings in `analysis/ticket45/checks.log`:

  | Angle | Hand fingertip − Warren, px | AT arrow tip − Denam, px |
  |---|---|---|
  | 0° | +0.2, −181 | −3.3, −139.6 |
  | 90° | −1.2, −166 (mirrored) | −3.3, −139.6 |
  | 180° | +0.8, −166 | −3.3, −139.6 |
  | 270° | −1.8, −185 (mirrored) | −3.3, −139.6 |

  Across: within 2 px; up: the hand bobs (its animation, about ±10 px). So neither marker is off its place.
- **What is different at 90° and 270°: the hand is mirrored** (knuckles on the left, the finger on the right of the hand: `analysis/harness/t45-hands.png`). The hand is a sprite the game keeps in its own data (RVA `0xd6ad40`, drawn by `0x39a5f0`/`0x39a670`/`0x39a720`… from the cursor code), always shown with direction 0, in its own bank slot (13 at Almorica) whose table reads "picture, mirrored, picture, mirrored". `facing.c` (ADR 0004) permutes every slot, so at 90° and 270° direction 0 got the mirrored entry; the hand animates, so it picks that up at its next keyframe. The stock game never shows it mirrored.
- **The AT label is not a mirrored sprite**: it reads "AT" at every angle (`analysis/harness/t45-ats.png`).
- A second sprite in the game's data, at RVA `0xd6adc0` (the view controller `+0x210`, bank slot 12, same kind of table), also animates on the free cursor and also flips at 90°/270°. Hiding it for a capture showed nothing missing; not identified (possibly the cursor box, whose corners pulse; a mirrored box looks the same). Left as it is.

## The fix

`mod/src/facing.c` leaves the cursor hand's bank slot out of the permutation (ADR 0004 gets a section saying so). It finds the hand's sprite once through the `lea rcx,[hand]` in the cursor move (`HAND_USER_PATTERN`, at `0x35f8c9`, one match), and at each update reads which bank slot the sprite points at (so it holds if a Battle loads the hand elsewhere) and gives that slot q = 0: the game's own table. Log: `facing: cursor hand sprite at RVA 0xd6ad40 (analysis copy: 0xd6ad40)` at start, `facing: cursor hand in slot 13, left as the game drew it` once in a Battle. Docs: `docs/camera-code.md` ("The cursor hand and the AT label"), `docs/mod.md` (log, hook table).

## Checks (2026-12-06)

- **After the fix, Almorica, cursor on Warren** (same framing as before): hand plain (not mirrored) at every angle, fingertip − Warren across +0.2, +0.8, +0.8, +0.2 px at 0°, 90°, 180°, 270°; AT − Denam −3.3 px each time. Cursor on Denam: hand plain at every angle, +0.5 px each. Units still turn (Denam shows his back at 90°), `map objects: 30 made to look their facing up again` at each turn.
- **After the fix, Golyat** (New Game, never saved), Denam's turn: free cursor (blue hand) and Move (red hand), each at the four angles: hand plain, straight over the cursor box on Denam's cell, fingertip +0.5 px; the AT label under it. Slot 13 there too.
- All readings: `analysis/ticket45/checks.log`; mod logs `analysis/ticket45/mod-before.log`, `mod-after-almorica.log`, `mod-after-golyat.log`.
- Saves: hashed before and after (`analysis/ticket45/saves-before.sha256`, `saves-after.sha256`): identical. Save 001 loaded twice (highlighted on the list each time, `t45-boot2.png`, `t45-r-list.png`), nothing saved. Backup in `analysis/ticket45/saves-backup/`.
- Game stopped, `dinput8.dll` removed from the game folder.

## Pictures

- Preview (private artifact): https://claude.ai/artifact/5qfSebe4AtWdEJUeemvqCJ (source `analysis/ticket45/preview/index.html`, pictures in `analysis/ticket45/preview/img/`).
- Full-size captures in `analysis/harness/`: before `t45-w-{000,090,180,270}.png`, after `t45-wa-{000,090,180,270}.png` (Almorica, cursor on Warren); after, cursor on Denam `t45-da-*.png`; Golyat after `t45-gf-*.png` (free cursor), `t45-gm-*.png` (Move); close-ups `t45-hands.png` (before), `t45-hands-after.png`, `t45-ats.png` (the AT label).

## How to see it in the game

`make install`, then either: load save 001, Gates of Almorica, on Denam's turn press `b` twice for the free cursor and turn with R/T (or L2 + right stick); or New Game to Golyat (`docs/testing.md`), Denam's turn. The hand should look the same at every Quarter Angle (finger on the left, knuckles on the right), as at 0°.

## Comments

- 2026-12-06, the user: "no, the hand can stay as it is, no mirroring. it is the hand of the player, detached from the gameplay". Read by the dispatcher as: the hand must never be mirrored by the turned view, which is what this ticket's fix does (the hand is drawn as the game loaded it at every angle). Accepted on that reading.
