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

**Status:** ready-for-human (2026-12-08): once those are done; needs the user's Nexus account
