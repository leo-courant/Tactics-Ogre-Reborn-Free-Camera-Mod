# 73: Faded walls and houses stay hidden behind the ground in front of them

**What to build:** A faded piece (ticket 67) is drawn half-transparent, but it must still be hidden by solid map in front of it, like any other face. Today it shows through the ground in front: on the hillside town `bg000_50_c0_t00` at 200°, the houses behind and below the front plateau show as see-through slabs over the plateau's grass and cliff.

Found by ticket 71's offline work, 2026-12-08: the plateau isn't a piece at all. Its offline reproduction matches the in-game capture exactly once the faded layer is drawn without the depth test, the check that hides faces behind nearer ones. The likely cause is `blend_begin(cmd, 0x80, 0x02, a)` in `fade_group` (`mod/src/fade.c`), which clears flag 0x02 on the assumption that it means "depth writes". If it is really the depth test, clearing it removes the test. Ticket 66 read 0x01 as the depth test and 0x02 as depth writes, but only from which flags let units show through; that needs settling in the game. Page: https://claude.ai/artifact/3y7dmcDKoJzk1D2Zch5VLG (pictures 1 to 3). The user chose this fix (dispatcher's Q39, "yes").

**Blocked by:** 72 (game lane).

**Status:** done (2026-12-08), accepted by the user

## Acceptance

- [x] Which flag is the depth test and which is depth writes, settled in the game and written in ticket 66's and 67's notes and in `docs/camera-code.md` (or where the render flags are documented).
- [x] The faded layer is depth-tested against the solid map, and doesn't write depth, so units behind it still draw whole. The faint figures keep drawing over everything, as now.
- [x] In the game, hillside town at 200° (ticket 67's view): the plateau is solid, and the houses behind it show only where nothing solid is in front. Almorica 180° and the walled yard 180° are unchanged apart from that. 60 fps.
- [x] A short preview page: the hillside town before/after first, plus Almorica 180° after, the rest as numbers.

## What was built

- `mod/src/fade.c`: `fade_group` draws the faded Pieces with flag 0x01 (depth writes) cleared instead of 0x02 (the depth test), so solid map in front of a faded Piece hides it, and units behind it still draw whole. The flags are switch fields now (`piece_on` 0x80, `piece_off` 0x01; `tools/memscan/fade.py` sets them in the running game). The Figures are unchanged (they clear both bits and set the compare to always); their compare edit now keys on fig_off's 0x02, the depth test, instead of 0x01 (the same with the default 0x03). Comments corrected.
- Docs: `docs/camera-code.md` "Render flags" (new: the flag word, 0x01, 0x02, 0x80, 0x08/0x10, 0x40, command 0x1f, how it was settled, the static path); `docs/mod.md` and ADR 0008 corrected; tickets 66 and 67 have a note.

## Findings: which flag is which (settled in the game)

- **0x02 is the depth test, 0x01 is depth writes** (command `0x2d`, the word at renderer `+0x98012c`). Ticket 66 had them the other way round.
- **The test.** Hillside town at 200°, cursor (18, 15), the same frame with the faded layer's cleared flag switched live (figures on): 0x02 cleared (ticket 67) draws the houses over the plateau (13.9% of the picture differs from the fade off); 0x01 cleared keeps the plateau solid (5.5%: the faded house in front and the figures; the plateau's grass and cliff are pixel for pixel the fade-off picture); none cleared 5.3%; both cleared 14.2%.
- **The writes.** Almorica 180°, cursor (7, 11), figures off: with 0x01 set, the faded castle wall cuts the units, move-range panels and braziers behind it (8.2% of the picture differs from 0x01 cleared); with 0x01 cleared they draw whole over it. Ticket 66 saw units show with either bit cleared because no depth test also means no depth writes.
- **Statically** (supporting only): the draw handler `0x16a110` puts bit 1 in the draw description's `+0x37` and bit 0 in `+0x39`; `0x6c519` copies them to the material state's `+0xd8` / `+0xd9`, `0xd0138` on to `+0x15c` (32-bit) and `+0x19c` (byte). Not followed to the Direct3D 11 call.

## Checks (2026-12-08)

Build: `analysis/ticket73/dinput8-tested.dll` (sha256 06c647ff1298fdd3..., this commit's source) for the yard run; the town and Almorica runs used `dinput8-probe.dll` (the same source with the old defaults 0x80 / 0x02), the flags set live with `fade.py`, so each before/after is one frame with one field switched. The user's `mod/edits/` exported by `make install` (only read). Save 001, muted; three runs (the town and the yard swapped in for Almorica's two map files, as tickets 67 and 72 did). Pictures `analysis/harness/t73-*.png`; logs `analysis/ticket73/mod-run*.log`.

| Scene | Fading | Faded triangles drawn / left out | Figures | Pixels changed by the fade, before → after | Before vs after | fps |
|---|---|---|---|---|---|---|
| Hillside town 200°, cursor (18, 15) | 8 | 1192 / 1530 | 9 | 13.9% → 5.5% | the plateau solid | 59.9 at rest (60.0 with the old flags, 60.0 fade off); 60.0 during an 8 s stick turn |
| Hillside town 215° (after the turn) | 7 | 1444 drawn | not read | 13.5% → 4.5% | the plateau solid | |
| Almorica 180°, cursor (7, 11) | 3 | 954 / 178 | 2 | 26.5% → 26.7% | 0.6% | 60.0 at rest |
| Walled yard `bg019_04_c4_t00` 180°, cursor (7, 6) | 1 | 1336 / 386 | 6 | 32.5% → 32.5% | 0.6% | 59.9 at rest, 60.0 during a stick turn |

Fading, triangles and Figures match ticket 67's rows for the same scenes. Two captures of one view a second apart differ by about 0.7% (idle animation), so 0.6% is no change. The decision's slowest frame (`ms_max`, code this ticket doesn't touch) reached 11.3 ms once during the town's turn (ticket 67 saw 2.4 ms; 1.4 ms at Almorica, 1.6 ms in the yard's turn); the frame count stayed at 60.

**State left:** the game stopped (I started all three runs; `tor.sh status` said not running before each). The game folder as found: no DLL, no edits folder, `tor-free-camera.ini` and `.log` put back from `analysis/ticket73/found/`, Almorica's two map files put back from `analysis/ticket73/bg-backup/` (hashes match `found/state.txt`, `found/state-after.txt`). Saves unchanged (`analysis/ticket73/saves-before.sha256`, `saves-after.sha256`). Disk: 82 GB free throughout.

Preview page: `analysis/ticket73/page/index.html` (5 pictures: the town before, after, a close-up pair, Almorica 180° after, the depth-writes pair; the rest as numbers).

## Comments

- 2026-12-08, the user: "73 accepted" (page https://claude.ai/artifact/Xm2m1kbiB7SWZFzX1GP1Tq). The 11.3 ms decision spike is noted in ticket 78.
