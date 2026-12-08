# 83: The Version Notice: a line on screen that says the mod is loaded

**What to build:** The mod draws a small line in a screen corner, `Free Camera <version>`, from the game's first frame until the title screen is left (a save loaded or a new game started), so a player sees at once that the mod is loaded and which version. If any part of the mod is off (a game update moved the code it looks for), the line reads `Free Camera <version>: N parts off, the game may have updated. See tor-free-camera.log` and stays up until the first Battle starts. Nothing is drawn in menus or Battles otherwise. The window title is left alone. See the Version Notice in `GLOSSARY.md`.

Decided by the user, 2026-12-08 (release grilling, Q3 and Q4).

**Blocked by:** none

**Status:** in progress (2026-12-08): an agent, for the 0.9.0 beta (ticket 94)

## Notes

- The mod draws nothing of its own on screen today. It does draw through the game's own render commands (Hidden Sides, the fade's caps: [ADR 0003](../../../docs/adr/0003-hidden-sides-generated-from-the-loaded-map.md), [ADR 0008](../../../docs/adr/0008-walls-and-houses-fade-by-pieces.md)), with no Direct3D 11 hook. Draw the text the same way: a small texture of the glyphs it needs, built into the DLL, nothing from the game.
- Find out first whether the mod can tell when the title screen is left. If it can't, the plain line shows for the first 30 seconds of drawing, and the parts-off line until the first Battle (the mod already knows when a Battle starts).
- "N parts off" counts the parts whose log line says off. Ticket 84 decides which of them also keep Camera Mode off. Their messages should agree.
- The version comes from `mod/VERSION` through `MOD_VERSION`, as the log's first line does.

## Acceptance

- [ ] On a normal start, the line is readable on the logos and the title screen at 1280×800 (Steam Deck) and 1920×1080, and gone once the title screen is left.
- [ ] With a part forced off (e.g. a pattern broken in a test build), the parts-off line shows and stays until the first Battle.
- [ ] Nothing is drawn in a Battle; 60 fps unchanged.
- [ ] Pictures of both lines on a short preview page before committing; `docs/mod.md` updated.
