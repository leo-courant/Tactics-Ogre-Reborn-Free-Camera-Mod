# 88: Version 1.0.0 and a changelog

**What to build:** Release grilling, 2026-12-08, Q9 and Q21.
- Set `mod/VERSION` to `1.0.0` when the release is cut (ticket 93), not before: until then builds stay 0.x.
- The rule, written at the top of `CHANGELOG.md`: patch for fixes only, minor for new features or settings, major for anything that makes an old ini or old edits stop working. `mod/VERSION` is the only place the number is written. It feeds the zip name, the log, the Version Notice, the git tag `vX.Y.Z` and Nexus's version field.
- `CHANGELOG.md` at the repo root: one entry per version, newest first, in player words. 1.0.0: "First release."
- `tools/package.sh` ships it as `CHANGELOG.txt` (Windows line endings) and checks that its newest entry names `mod/VERSION`, failing otherwise.

**Blocked by:** none

**Status:** ready-for-agent (2026-12-08)

## Acceptance

- [ ] `make package` builds a zip with `CHANGELOG.txt`, and fails when the changelog's top entry doesn't match `mod/VERSION`.
- [ ] `docs/mod.md` says how to cut a version.
