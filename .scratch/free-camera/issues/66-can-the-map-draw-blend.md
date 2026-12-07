# 66: Game probe: can part of the map be drawn see-through?

**What to build:** A short probe in the game that settles one question for ticket 67's window: can part of a battle map be drawn half-transparent using only the game's own render commands, which the hook already has? The answer comes with a picture.

Decided by the user, 2026-12-07, in ticket 57's interview (Q10, Q16): probe first, then a real fade if it can; otherwise a screen-door. Never hook Direct3D 11.

**Blocked by:** none. Game lane: it runs the game and needs probe code in the hook.

**Status:** ready-for-agent (2026-12-07)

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

- [ ] The answer (yes, or no with why) is written in this ticket with the evidence.
- [ ] If yes: an in-game capture of a turned view with one wall drawn half-transparent and a unit visible behind it, and how to do it, for ticket 67.
- [ ] If no: the same capture with a screen-door (checker of cut-out texels) instead, for ticket 67.
- [ ] The shipped mod's behaviour is unchanged. Probe code is only committed if ticket 67 will reuse it, and then only switched off. No Direct3D 11 hook. `mod/edits/` is not touched.

## Comments
