# 88: Version 1.0.0 and a changelog

**What to build:** Release grilling, 2026-12-08, Q9 and Q21.
- **Changed by the user, 2026-12-08:** the first upload is a beta, `0.9.0` (ticket 94). Set `mod/VERSION` to `0.9.0` in this ticket; `1.0.0` comes with ticket 93.
- The rule, written at the top of `CHANGELOG.md`: patch for fixes only, minor for new features or settings, major for anything that makes an old ini or old edits stop working. `mod/VERSION` is the only place the number is written. It feeds the zip name, the log, the Version Notice, the git tag `vX.Y.Z` and Nexus's version field.
- `CHANGELOG.md` at the repo root: one entry per version, newest first, in player words. 0.9.0: "First public beta."
- `tools/package.sh` ships it as `CHANGELOG.txt` (Windows line endings) and checks that its newest entry names `mod/VERSION`, failing otherwise.

**Blocked by:** none

**Status:** ready-for-human (2026-12-08): awaiting the user's review

## Acceptance

- [x] `make package` builds a zip with `CHANGELOG.txt`, and fails when the changelog's top entry doesn't match `mod/VERSION`.
- [x] `docs/mod.md` says how to cut a version.

## Done (2026-12-08, branch ticket-88)

- `mod/VERSION` is `0.9.0`. `CHANGELOG.md` at the repo root: the rule at the top (1.2.3 to 1.2.4 fixes only; to 1.3.0 new features or settings; to 2.0.0 anything that makes an older `tor-free-camera.ini` or `tor-free-camera-edits` folder stop working), then `## 0.9.0`: "First public beta." and six short lines of what the mod does. Plain text, no markdown marks beyond the headings, since players read it as `CHANGELOG.txt`.
- `tools/package.sh`: before anything slow, reads the first `## X.Y.Z` line of `CHANGELOG.md` and stops if it isn't `mod/VERSION` (`package: CHANGELOG.md's newest entry is '0.9.0', mod/VERSION is '0.9.1': add a '## 0.9.1' entry at the top`). Ships it as `CHANGELOG.txt` with Windows line endings, added to the zip by its own `zip` line after the main one, so ticket 85's change to the main line (the ini out of the zip) merges cleanly (checked with `git merge-file` on a simulated 85 change: no conflict).
- `docs/mod.md`: a "Cut a version" section after Build: the number lives only in `mod/VERSION`, what it feeds, the four steps, and what `make package` needs.
- **Checked:** `make package` in the worktree: `build/tor-free-camera-0.9.0.zip` (1 min 45 s from an empty cache), `README.txt` titled 0.9.0, `CHANGELOG.txt` with CRLF; 347 files: dinput8.dll, tor-free-camera.ini, README.txt, LICENSE.txt, CHANGELOG.txt, tor-free-camera-edits/ with story-rooms.txt, 237 maps' edits files and 105 cut-out masks. A temporary `0.9.1` in `mod/VERSION`, and the `## 0.9.0` line taken out, each made it fail at once (exit 2); both reverted.
- **What `make package` needs:** Zig (`~/.local/opt`), the game installed (the edits' check and export only read `Data/bg`), and the editor's venv (`analysis/editor/venv`, gitignored). In a worktree, a symlink to the main tree's venv works; the map cache (`analysis/editor/cache`) is rebuilt in the worktree on first run.
