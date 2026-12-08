# 93: Publish 1.0.0

**What to do:** Release grilling, 2026-12-08, Q9, Q12, Q14, Q17.
1. Act on ticket 89's findings (the user's call), then make the GitHub repo public.
2. Set `mod/VERSION` to `1.0.0`, date the changelog entry, `make package`, tag `v1.0.0`.
3. A GitHub Release with the zip and the changelog entry.
4. Upload the same zip to Nexus Mods (https://www.nexusmods.com/games/tacticsogrereborn) as the main file, version 1.0.0, with the page from ticket 91, the pictures from ticket 90, the AI tags, and a link to the GitHub release; then link the Nexus page from the GitHub release and the README.
5. Optional: one post in the Moogles & Mods Discord's Tactics Ogre: Reborn section.

The agent prepares steps 2 and 3 and the upload's text; the user does everything that needs their accounts (making the repo public, the Nexus upload, Discord).

**Blocked by:** 89, 91, 92, 94

**Status:** ready-for-human (2026-12-08): once 89, 91 and 92 are done; needs the user's GitHub and Nexus accounts

## Acceptance

- [ ] The zip on Nexus and on GitHub are the same bytes (same SHA-256), and Nexus's virus scan has passed.
- [ ] The README's front page (ticket 56) links to the Nexus page.

## Comments
- 2026-12-08, the user: a 0.9.0 beta goes on Nexus first (ticket 94); 1.0.0 follows it.
