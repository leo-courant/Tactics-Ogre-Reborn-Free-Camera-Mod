# 100: The front README shows everything, with recordings, the map editor included

**What to build:** the repo's `README.md` rebuilt on the model of the FFTA2 One Screen project's README: why, then each feature with a picture or a recording right under it, before and after where that says most, and a page with more. Screen recordings of the map editor in use: the list of maps, turning a map and filling its holes, painting, copy and paste, shaping a floating map. Links to the install page and the research document.

Asked by the user, 2026-12-10: "look at the [FFTA2] README page, and the rest I want the Git to have screen recordings of it. I want the map editor to be shown, etc."

Recordings are animated WebP or GIF in `docs/media/` (GitHub doesn't play an mp4 stored in the repo).

**Changed by the user, 2026-12-10:** one video of the editor, not several: `make editor` in a terminal, the browser opening on the list of maps, one map picked and spun around. "That's good enough."

**Blocked by:** none

**Status:** ready-for-human (2026-12-10): committed and pushed at the user's word; awaiting their look on GitHub

## Acceptance

- [x] Every feature in the README has a picture or a recording.
- [x] The map editor is shown in use, with recordings of the real editor.
- [ ] The user has seen it on a preview page and accepted it.

## Notes

- The same editor video at 1920x1080 is `build/media/map-editor.mp4` in the worktree `tor-100`, not in git.
- `docs/gallery.md`: most pictures are captures from tickets 59 to 82; the captions name the ones an earlier build made. Fresh ones would need the game.
