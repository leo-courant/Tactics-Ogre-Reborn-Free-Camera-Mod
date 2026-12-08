# 89: Check the repo's whole history before it goes public

**What to build:** The GitHub repo goes public at release (release grilling, 2026-12-08, Q12). Before that, check every commit of every branch for:
- anything from the game: exe or DLL copies, `.pac`/`.dat`/`FileTable.bin`, textures, map files, pictures cut from the game's atlases (the in-repo preview pages and screenshots are a judgement call: list them for the user);
- saves;
- the developer's machine paths, user name and email address beyond the git author line;
- secrets or tokens.

`/analysis/` and `/build/` are gitignored now, but may not always have been.

**Blocked by:** none

**Status:** ready-for-agent (2026-12-08)

## Notes

- Report only; change no history. If anything has to go, the ticket lists it with the commits, and the user decides how (rewrite with `git filter-repo`, or publish a fresh squashed repo). Many sessions share this working tree, so a history rewrite is the user's call and is done when no other session is working.
- Screenshots of the game on the mod page and in ticket 56's README are the usual fair use of mod pages, and not the same as shipping game files. Still list every image in the repo with where it came from.

## Acceptance

- [ ] A list per category, with commits and paths, or "none found", and the commands used, so it can be rerun.
