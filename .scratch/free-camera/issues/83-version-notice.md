# 83: The Version Notice: a line on screen that says the mod is loaded

**What to build:** The mod draws a small line in a screen corner, `Free Camera <version>`, from the game's first frame until the title screen is left (a save loaded or a new game started), so a player sees at once that the mod is loaded and which version. If any part of the mod is off (a game update moved the code it looks for), the line reads `Free Camera <version>: N parts off, the game may have updated. See tor-free-camera.log` and stays up until the first Battle starts. Nothing is drawn in menus or Battles otherwise. The window title is left alone. See the Version Notice in `GLOSSARY.md`.

Decided by the user, 2026-12-08 (release grilling, Q3 and Q4).

**Blocked by:** none

**Status:** in progress (2026-12-09): merged onto ticket 84 (release-0.9.0), builds; game runs to do (the user was playing, runs wait until the game is free)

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

## Findings

### Offline (2026-12-08, agent)

- **Where to draw.** The game records each frame's whole picture as one command list and then plays it, both on its main thread: `0x2c1860` records (called at `0x1ded75`), `0x1a19c0` plays (at `0x1dedff`). `0x2c1860` ends with a `jmp` to the list's close (`0x298090`, which records the end command). The mod points that jmp at its own function, which records the notice and then closes the list, so the notice is the last thing drawn, on every screen: logos, title, menus, Battles. Facts in `docs/camera-code.md`, "The frame's command list".
- **How to draw, without a texture.** The game's own untextured fill (`0x273270`) records vertex format `0x64` (a colour, then x, y, z as floats, "through": already on the screen) and primitive 6 (the PSP's sprites: two corners per rectangle). The notice does the same with the mod's own 5 x 9 pixel font: each run of lit pixels is one rectangle, white over a black shadow one font pixel down and right (the plain line: 162 rectangles; the parts-off line: 698). That needs no texture at all, so nothing is created in the game's renderer; the ticket's "small texture" became rectangles, which look the same at whole-pixel sizes. Around the draw the render flags are pushed, depth test and writes, blending, alpha test, lighting and stencil cleared, then popped.
- **The screen space.** Through positions and the scissor are in a 480 x 270 screen, y down, stretched over the render target (the scissor handler `0x16d550` divides by 480 and 270; the game's UI divides its 1920 x 1080 layout by 4 before its through sprites, `0x19268e`). The notice is laid out in the render target's pixels (the renderer `0xf6c780`, `+0x980210`) and divided down, so each font pixel is a whole number of screen pixels: 3 at 800 and 1080, 5 at 1440.
- **The title screen can be told.** `Title::MasterControl` (RTTI, vtable `0x691d88`) is a singleton at `0xf30e48`: created by `0x4247d0` when null, cleared by its destructor (`0x4240ec`). Its siblings are the title's TopMenu, TitleBG, ChrMake, BirthDayInputMenu and MenuTarot, so a New Game keeps it through the name, birthday and tarot questions. The plain line shows until it has been seen and is gone; the 30-second fallback is only for a game where its pattern isn't found.
- **Parts off.** First built as its own `part_off(name)` list; since the merge onto ticket 84 (2026-12-09) the notice reads 84's table instead (`mod/src/parts.c`, `parts_off()`), the one list of parts. So the notice's N and the log's `parts: N off: ...` line are the same count by construction (one function), and partial fallbacks 84 doesn't count as parts (hidden sides' vertex ring, mode 4's pan scale) no longer count here either. When a needed part is off the extras aren't tried, so N counts only the needed parts off. The notice is not itself a part (if it can't start nothing shows; its log line says so), nor is the title screen's pattern (its miss is the 30-second fallback). With yaw off there is no battle camera, so the parts-off line goes with the title screen rather than at the first Battle; the first-frame log line says so.
- **Checks run offline.** The three patterns match once each in the analysis copy and give the expected addresses (frame record `0x2c1860`, its calls `0x298100`, `0x1985d0`, `0x298090`; title `0xf30e48`; renderer `0xf6c780`; frame size `0xc9aaec`/`0xc9aaf0`). The layout (`notice_text.c`) built natively and drawn into pictures (`analysis/ticket83/run.sh`): both lines at 1280 x 800 and 1920 x 1080 fit with room to spare, the whole font reads cleanly, and wrapping works on a narrow screen. `make dll` builds with `-Werror`; a test build with glow's pattern broken is `analysis/ticket83/partsoff/dinput8.dll`.
- **Analysis switch:** `tools/memscan/notice.py` (`on`, `where`, `space`, `force`, and `fps` from the mod's frame counter), to try the other place to draw (before the layers) or the other screen spaces in one session if the first run shows nothing.
