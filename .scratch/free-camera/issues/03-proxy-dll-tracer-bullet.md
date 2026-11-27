# 03: Proxy DLL tracer bullet

**What to build:** A do-nothing mod DLL that the unmodified game loads under Proton, proving the ADR 0001 path end to end. It is a proxy for one of the DLLs the game imports, forwards everything to the real one, waits until the DRM wrapper has decrypted the game's code, then finds one known game function by byte pattern and writes what it found to a log file. The game plays normally with it installed.

**Blocked by:** 01

**Status:** done (2026-11-27); the last box holds only in a corrected form (see Result)

- [x] The DLL builds from this repo with a documented, repeatable command (`mod/build.sh`; two builds give the same bytes)
- [x] The stock, still-wrapped game loads it under Proton via `WINEDLLOVERRIDES`, and the log shows it was loaded (it also loads without the override, see Result)
- [x] The log shows the hook point being found by byte pattern after decryption, at an address that matches the unwrapped analysis copy (allowing for relocation)
- [x] Nothing is hooked from `DllMain`; the wait for decryption is explained in the code
- [x] The game reaches a Battle from the test save with the DLL installed and behaves as without it
- [ ] ~~Removing the override returns the game to stock~~ Removing the override does not; deleting `dinput8.dll` from the game folder does (checked)

## Result

How to build, install and read the log: `docs/mod.md`. Source: `mod/src/`.

- **Proxy.** The DLL is `dinput8.dll`; the game imports only `DirectInput8Create` from it. All five exports go through to the system's real `dinput8.dll`, which is loaded on first use. The pad worked throughout testing.
- **Toolchain.** Zig 0.17.1 (`zig cc`, MinGW-w64 target), unpacked into `~/.local/opt` with the user's OK. The download command and checksum are in `docs/mod.md`.
- **Waiting for decryption.** `DllMain` only redirects the exe's `_initterm_e` import slot. That runs the C runtime startup's first `_initterm_e` call, which comes from `.text` (return RVA `0x550b7b`, the same as in the analysis copy), after the stub has decrypted the code and before any game initializer. The slot is then put back.
  - The first attempt used `GetSystemTimeAsFileTime` (from `__security_init_cookie`, the very first import call in the analysis copy). It never fired: the loader had already set the security cookie, so the call is skipped.
- **The hook point found.** The game's XInput pad poll is a pattern of 76 bytes with RIP-relative operands wildcarded. In the analysis copy it matches once in `.text`, at RVA `0x10a420`, and never in the encrypted exe. In the running game:
  - From `DllMain` it finds 0 matches, because the code is still encrypted.
  - After the wait it finds 1 match, at RVA `0x10a420`. The pad table its `lea` points to is at RVA `0xfc5910`, matching the analysis copy.
  - Wine loaded the exe at its preferred base `0x140000000`. The mod still works with RVAs, so a relocated exe is covered.
- **Behaves as stock.** Two runs went from the test save to Denam's first turn, one with the mod and one without, with the same inputs: the cursor, all three Preset Views, and zoom. They behaved the same. Bapal's HP/MP differ between runs, but they differ between two stock runs too (MP 48 vs 50), so the game rolls them per Battle.
- **The override isn't needed (correction).** Under Proton Experimental, Wine loads a `dinput8.dll` found next to the exe before its built-in one, with no `WINEDLLOVERRIDES` and no override in the prefix. Proton's log confirms it: `DINPUT8.dll ... native`.
  - Removing the override therefore leaves the mod running. Deleting the file returns the game to stock: Proton's log then shows the built-in dinput8 and no mod log is written.
  - This affects ticket 11's install instructions.
- **Game folder.** It was left stock after testing (`Data`, `steam_api64.dll`, the exe).
