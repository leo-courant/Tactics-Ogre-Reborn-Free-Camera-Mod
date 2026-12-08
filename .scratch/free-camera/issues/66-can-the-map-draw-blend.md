# 66: Game probe: can part of the map be drawn see-through?

**What to build:** A short probe in the game that settles one question for ticket 67's window: can part of a battle map be drawn half-transparent using only the game's own render commands, which the hook already has? The answer comes with a picture.

Decided by the user, 2026-12-07, in ticket 57's interview (Q10, Q16): probe first, then a real fade if it can; otherwise a screen-door. Never hook Direct3D 11.

**Blocked by:** none. Game lane: it runs the game and needs probe code in the hook.

**Status:** done (2026-12-07), accepted by the user

## What is known (offline)

Read `analysis/camera-grill/facts.md` section 1 first:

- **How the map draws.** Each map is one alpha-test draw: every pixel is shown or cut out.
- **Blending exists elsewhere.** Effects blend, and so does the `bg_2` shader: render flag 0x80 together with command 0x18's mode looks like "blend on".
- **The hook's command context.** It could record the game's own state commands (`0x1a1450` flags, `0x1a0940` mode) around an extra draw of its own.

## Questions to answer in the game

- Does the `bg` map draw have a blending state bound, and does flag 0x80 + command 0x18 mode 4 mean "source alpha over"?
- Can the hook draw a few of the map's own faces again, at half alpha, using the game's state commands, and have them come out see-through?
- Draw order: is the map drawn before the units? A see-through wall must not hide the units behind it.

## Acceptance

- [x] The answer (yes, or no with why) is written in this ticket with the evidence.
- [x] If yes: an in-game capture of a turned view with one wall drawn half-transparent and a unit visible behind it, and how to do it, for ticket 67.
- [x] If no: not needed (the answer is yes).
- [x] The shipped mod's behaviour is unchanged. Probe code is only committed if ticket 67 will reuse it, and then only switched off. No Direct3D 11 hook. `mod/edits/` is not touched.

## Comments

## Answer (2026-12-07, in the game)

**Yes: part of a map can be drawn really half-transparent, with the game's own commands and no Direct3D 11 hook.** Around one extra draw of the faces to fade, record:

1. command `0x2b` push the render flags (mask `0x82`), command `0x2d` flag `0x80` on (blending), command `0x2d` flag `0x02` off (no depth write);
2. command `0x39` Color = (1, 1, 1, *a*), e.g. *a* = 0.4 or 0.5;
3. draw the faces (the group's texture, shader and blend mode stay as the map set them: command `0x18` mode 4);
4. command `0x39` Color = (1, 1, 1, 1) (what the game itself puts back after its own translucent panels), command `0x2c` pop the flags.

The faces must be left out of the map's own draw and drawn after the rest of it. Units are drawn after the map, so with the faded faces writing no depth, a unit behind the wall shows whole, over the faded wall (as do the move-range panels).

**Pictures** (preview page: `analysis/ticket66/page/index.html`; in-game, Gates of Almorica `bg003_01_c0_t00`, test save 001, the enemy Simond at cell (7, 11) hidden behind the castle):
- 180°: `analysis/ticket66/page/img/t66-A-off.png` (probe off), `t66-B-fade04.png` (alpha 0.4), `t66-D-fade05.png` (alpha 0.5), `t66-C-hole.png` (the same faces left out, for comparison); crops `crop-*.png`.
- 225°: `t66-y225-off.png`, `t66-y225-fade05.png`.
- Controls: `t66-E-no80.png`, `t66-F-80-alpha1.png`, `t66-flags-sheet.png`, `t66-e2-all-a04-f80.png` (the whole map at alpha 0.4).

**Evidence:**
- **Blending is gated by flag 0x80.** Color.w 0.4 on the whole map without 0x80 changed nothing (`t66-E-no80`: the wall stays opaque). With 0x80 the whole map went see-through (`t66-e2-all-a04-f80`). 0x80 with alpha 1 looks exactly like the probe off (`t66-F-80-alpha1`).
- **"Source alpha over".** Statically: command `0x18`'s mode goes through the table at `0xba4898` = [1,2,3,0,0,12,13,14,4] to a blend kind, and the D3D11 backend's blend setter (`0x1400595d0`, vtable `0xbb8e68` slot `0x70`) takes kind *k* from the tables at `0xb9a0d0` / `0xb99fb0` (op, src, dest, then alpha's): kind 0 (mode 4, the map's) = ADD, SRC_ALPHA, INV_SRC_ALPHA; kind 1 (mode 0) = ONE, ZERO, and BlendEnable = (kind != 1). How flag 0x80 reaches that setter wasn't traced; in the game it acts as the switch. Modes 5–7 (kinds 12–14) use a blend factor and don't make a plain fade.
- **Where the alpha comes from.** The bg vertex shader's `o1.w = Color.w * BlendColor.w`. Color is the renderer's `+0x980170`, set by command `0x39` (recorder `0x1a0a60`); the game itself draws translucent panels with Color (1, 1, 1, 0.3) and restores (1, 1, 1, 1) (`0x39a565`, `0x3a53d3`). BlendColor is 1 unless flag 0x80 and mode 6.
- **Depth.** Clearing flag 0x01 or 0x02 for the faded faces lets the units behind show; 0x08 and 0x10 change the lighting instead (`t66-flags-sheet`, in that order). The draw handler (`0x16a838`) reads bit 0 as the gate of bit 1, so 0x01 reads as depth test and 0x02 as depth write: 0x02 is the one to clear (the faded faces still test against the map in front of them).
- **Draw order.** Map, then units and panels: `t66-E-no80` (no depth write, no fade) shows the units drawn over the opaque wall.
- **The command format** (for recording without the game's recorders): each command is taken from the context's allocator (`cmd+0x18`, its `+0x10` the next free byte): next pointer, then `size << 16 | id`, then the payload; `cmd+0x10` is the list's tail. Flags are a stack: `0x2b` (payload: mask) pushes, `0x2c` pops and puts the masked bits back, `0x2d` (bits, on) sets or clears.

**For ticket 67:**
- The faded faces stack, in mesh order: every face in the window (the front wall, the castle's inner faces) is drawn at alpha *a* without depth writes, unsorted, so a farther face drawn later blends over a nearer one. The result depends on how many layers the window holds. Fitting the 180° captures between the wall and the hole gives about 0.2 of the front wall left at *a* = 0.4 and 0.5 (rough: the inner layers are in neither reference). No artefact was visible at 180° or 225°. Picking only the faces nearest the eye, or drawing the window's faces far to near, would make *a* mean what it says.
- The probe's window (faces within 1.5 cells of the line from a point toward the eye, reaching 0.5 above it) is a test only, and the probe has no cursor position: the centre was set by hand from the cursor cell found in memory (cell (7, 11) at several heap addresses, `analysis/ticket66/cellscan.py`). Ticket 67 needs the cursor's cell from the game.

**Code (committed switched off):** `mod/src/blend_probe.c` (the commands, the window test; defaults are the answer above, `on` 0), the split in `mod/src/hidden_sides_hook.c` (`probe_draw`: the group and its new faces without the window's, then the window's), and `tools/memscan/blend_probe.py` to drive it in the running game (`on=1` fades, `on=2` leaves the faces out, `on=3` draws them after the rest unchanged). With `on` 0 the hook takes the same path as 32c2aac. No Direct3D 11 call; `mod/edits/` untouched. The game folder was put back as found (no `dinput8.dll`, no edits folder, the ini and log restored); the save files hash the same as before.


- 2026-12-07, the user, on the preview (https://claude.ai/artifact/VSgJFGTb7NcKRPCWFiz8D2): "We're getting there for the map disappearing." Accepted as the answer: the fade works. What fades and how much goes to ticket 69's samples, then 67.

- 2026-12-08, ticket 73 (settled in the game): the depth bits are the other way round. **0x02 is the depth test, 0x01 depth writes.** Clearing 0x02 for the faded faces drew them over the solid map in front of them (the hillside town at 200°); clearing only 0x01 keeps them hidden behind it, and units behind a faded wall still draw whole. Both bits let the units behind show, as this ticket saw, because no depth test also means no depth writes. Step 1 above should read "command `0x2d` flag `0x01` off (no depth write)". Details: `docs/camera-code.md`, "Render flags".
