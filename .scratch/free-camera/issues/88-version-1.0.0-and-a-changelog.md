# 88: Version 1.0.0 and a changelog

**What to build:** Release grilling, 2026-12-08, Q9 and Q21.
- **Changed by the user, 2026-12-08:** the first upload is a beta, `0.9.0` (ticket 94). Set `mod/VERSION` to `0.9.0` in this ticket; `1.0.0` comes with ticket 93.
- The rule, written at the top of `CHANGELOG.md`: patch for fixes only, minor for new features or settings, major for anything that makes an old ini or old edits stop working. `mod/VERSION` is the only place the number is written. It feeds the zip name, the log, the Version Notice, the git tag `vX.Y.Z` and Nexus's version field.
- `CHANGELOG.md` at the repo root: one entry per version, newest first, in player words. 0.9.0: "First public beta."
- `tools/package.sh` ships it as `CHANGELOG.txt` (Windows line endings) and checks that its newest entry names `mod/VERSION`, failing otherwise.

**Blocked by:** none

**Status:** in progress (2026-12-08): an agent, for the 0.9.0 beta (ticket 94)

## Acceptance

- [ ] `make package` builds a zip with `CHANGELOG.txt`, and fails when the changelog's top entry doesn't match `mod/VERSION`.
- [ ] `docs/mod.md` says how to cut a version.
