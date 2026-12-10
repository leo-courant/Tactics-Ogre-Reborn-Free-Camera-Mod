# 94: Publish the 0.9.0 beta on Nexus Mods

**What to do:** The user decided on 2026-12-08: "go ahead, call it 0.9.0 beta". A beta goes on Nexus Mods before 1.0.0 (ticket 93), so the user can play it and players can send feedback.

1. `mod/VERSION` is `0.9.0` and the changelog says "First public beta." (ticket 88). Then run `make package`.
2. The user uploads the zip to Nexus Mods (https://www.nexusmods.com/games/tacticsogrereborn) as the main file, version 0.9.0, marked beta. They add the page from ticket 91 with "beta" in the title and the pictures from ticket 90, and set the AI tags.
3. The GitHub repo stays private for the beta. Ticket 89's history check and the GitHub release wait for 1.0.0.

**Needed first:**
- **83:** the Version Notice.
- **84:** turning is all or nothing.
- **85:** settings survive an update.
- **88:** the version and the changelog.
- **87:** the README, without the TO:R Editor section.
- **90** and **91:** the pictures and the page.
- The user plays the release zip once on Bazzite: install it from the zip, play a Battle, uninstall.

**Left for 1.0.0:**
- **86:** the second DLL name.
- **89:** the history check.
- **92**'s full test, including the Steam Deck.

**Blocked by:** 83, 84, 85, 87, 88, 90, 91

**Status:** ready-for-human (2026-12-10): the user tries the zip on the Deck, then uploads; needs the user's YouTube and Nexus accounts

## Left to do (2026-12-10)

83, 84, 85, 87, 88, 90 and 91 are in, on branch `release-0.9.0`; so is 96's fix.

- [ ] The user installs the zip on their Deck by `docs/install.md` and plays a Battle (ticket 97).
- [ ] The sentences that say the Deck hasn't been tried are updated: `README.md` (Status), `docs/install.md` (On a Steam Deck), `docs/release/nexus-page.bbcode` (Where it has been tested), `mod/dist/README.txt` (top). The last one ships in the zip: run `make package` again.
- [ ] The user uploads the clip (`build/media/free-camera-0.9.0.mp4` in the worktree `tor-90`, not in git) to YouTube; its ID replaces `YOUTUBE_ID` in `README.md` and the Nexus page.
- [ ] The user uploads the stills in `docs/media/` to Nexus (main image: `same-spot-turned.jpg`); their links replace `IMAGE_URL(...)`.
- [ ] The user uploads the zip, the page and the summary, with the AI tags.
- [ ] The page's link replaces `NEXUS_URL` in `README.md` and `docs/install.md`.
