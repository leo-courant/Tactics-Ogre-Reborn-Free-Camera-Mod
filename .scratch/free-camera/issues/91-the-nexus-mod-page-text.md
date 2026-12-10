# 91: The Nexus mod page text

**What to build:** The mod page, kept in the repo as `docs/release/nexus-page.bbcode` (Nexus's description editor takes BBCode) with a `summary.txt` of at most 350 characters. Release grilling, 2026-12-08, Q14 to Q19. Sections:
1. What it does (a short paragraph, then the main points).
2. Clip and screenshots (ticket 90).
3. Requirements: the Steam version, 1.0.8.0 (build 15883459). No other mod needed.
4. Install, update, uninstall: Windows (marked untested), Linux/Proton, Steam Deck. Manual download only: Nexus has no Vortex support for this game.
5. Controls (controller, keyboard and mouse).
6. Changing the speed: the four entries, and the Steam Deck's Desktop Mode.
7. Compatibility: TO:R Editor's runtime options and other `dinput8.dll` mods, with the rename to `xinput9_1_0.dll` (ticket 86).
8. Known limits.
9. FAQ: no Version Notice (the Proton launch option, a wrong folder); Camera Mode does nothing on a PlayStation pad (turn Steam Input on); an antivirus flags the DLL (it hooks the game's code, as every DLL mod does; the source is public).
10. What's in the zip: the mod's own files, coordinates and on/off masks, no game images (Q19).
11. AI disclosure (Q17): tag **AI-Generated Content**, plus **AI Media** for the page text if an agent drafts it. Say plainly that the mod was written with Claude under the author's direction and tested by them in the game. Link the public repo as its history.
12. Licence (MIT), source (GitHub), credits.

Built from the same facts as `mod/dist/README.txt` (ticket 87). Before each release, check the two against each other. Ticket 56 links here for players rather than repeating it.

**Blocked by:** 87, 90

**Status:** done (2026-12-10), accepted by the user; the video and image links are filled in at upload (ticket 94)

## Notes

- Nexus's rules (help articles 28, 136 and 180, read 2026-12-08): every file is virus-scanned, so a hooking DLL may sit in manual review for a while. No asking for endorsements or donations. AI disclosure is mandatory for new uploads.
- The upload form's fields (category, tags, permissions) weren't visible to the research. Fill them in with the user at upload (ticket 93).

## Acceptance

- [x] The user has read the page as rendered (preview the BBCode as HTML) and accepted it.
