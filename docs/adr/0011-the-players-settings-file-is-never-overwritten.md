# The player's settings file is never shipped over or rewritten

The release zip has no `tor-free-camera.ini`. The mod writes the file with the defaults when it's missing, as it always has. When a later version adds entries, the mod appends the missing ones with their comments at the end of an existing file, under `; added by <version>`, and never changes, reorders or removes a line the player has. Decided by the user on 2026-12-08 (release grilling, Q6 and Q7).

## Why

Players update by unzipping over the game folder. A shipped ini would replace their edited speeds and bindings each time. The DLL embeds the same defaults, so the shipped file added nothing. Appending keeps new settings discoverable without touching what the player chose.

## Considered options

- **Ship the ini under another name (`tor-free-camera.default.ini`):** two files that look alike, and the defaults are already in every freshly written file.
- **Leave missing entries silent (as before):** the default still applies, but the player never learns the setting exists.
