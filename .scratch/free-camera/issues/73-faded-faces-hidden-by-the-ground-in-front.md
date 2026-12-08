# 73: Faded walls and houses stay hidden behind the ground in front of them

**What to build:** A faded piece (ticket 67) is drawn half-transparent, but it must still be hidden by solid map in front of it, like any other face. Today it shows through the ground in front: on the hillside town `bg000_50_c0_t00` at 200°, the houses behind and below the front plateau show as see-through slabs over the plateau's grass and cliff.

Found by ticket 71's offline work, 2026-12-08: the plateau isn't a piece at all. Its offline reproduction matches the in-game capture exactly once the faded layer is drawn without the depth test, the check that hides faces behind nearer ones. The likely cause is `blend_begin(cmd, 0x80, 0x02, a)` in `fade_group` (`mod/src/fade.c`), which clears flag 0x02 on the assumption that it means "depth writes". If it is really the depth test, clearing it removes the test. Ticket 66 read 0x01 as the depth test and 0x02 as depth writes, but only from which flags let units show through; that needs settling in the game. Page: https://claude.ai/artifact/3y7dmcDKoJzk1D2Zch5VLG (pictures 1 to 3). The user chose this fix (dispatcher's Q39, "yes").

**Blocked by:** 72 (game lane).

**Status:** ready-for-agent (2026-12-08)

## Acceptance

- [ ] Which flag is the depth test and which is depth writes, settled in the game and written in ticket 66's and 67's notes and in `docs/camera-code.md` (or where the render flags are documented).
- [ ] The faded layer is depth-tested against the solid map, and doesn't write depth, so units behind it still draw whole. The faint figures keep drawing over everything, as now.
- [ ] In the game, hillside town at 200° (ticket 67's view): the plateau is solid, and the houses behind it show only where nothing solid is in front. Almorica 180° and the walled yard 180° are unchanged apart from that. 60 fps.
- [ ] A short preview page: the hillside town before/after first, plus Almorica 180° after, the rest as numbers.

## Comments
