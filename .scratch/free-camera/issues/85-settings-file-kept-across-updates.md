# 85: A player's settings survive an update

**What to build:** [ADR 0011](../../../docs/adr/0011-the-players-settings-file-is-never-overwritten.md).
1. Take `tor-free-camera.ini` out of the release zip (`tools/package.sh`). The mod already writes it when it's missing.
2. On start, if the existing file lacks entries that this version knows, append them with their comments at the end, under `; added by <version>`, in the same section layout as the shipped defaults. Never change, reorder or remove a line the player has.

Decided by the user, 2026-12-08 (release grilling, Q6 and Q7).

**Blocked by:** none

**Status:** in progress (2026-12-08): an agent, for the 0.9.0 beta (ticket 94)

## Notes

- Appended entries need their section header: if the file's last section isn't the right one, append a new `[camera]` (etc.) header before them. The reader must accept a section that appears twice. Check `mod/src/settings.c`.
- Old names that are still read (`invert_stick_zoom`, read as `invert_dpad_zoom`) count as present: don't append the new name beside them.
- `settle_degrees`, skipped without a word, stays skipped.
- Write the file safely (write a temp file, then rename), so a crash never leaves a half file, and only when something is missing.
- The mod reloads the file within a second of a change. The append must not set off an endless reload loop.

## Acceptance

- [ ] The zip has no ini. A fresh install writes the defaults as before (byte-identical to `mod/tor-free-camera.ini`).
- [ ] A file from before ticket 65 (no tilt entries) gains exactly the missing entries at the end; the player's lines are byte-identical before and after.
- [ ] A complete file is never written to.
- [ ] `docs/mod.md`'s settings section and `mod/dist/README.txt` say both.
