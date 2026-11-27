# 03: Proxy DLL tracer bullet

**What to build:** A do-nothing mod DLL that the unmodified game loads under Proton, proving the ADR 0001 path end to end. It is a proxy for one of the DLLs the game imports, forwards everything to the real one, waits until the DRM wrapper has decrypted the game's code, then finds one known game function by byte pattern and writes what it found to a log file. The game plays normally with it installed.

**Blocked by:** 01

**Status:** ready-for-agent

- [ ] The DLL builds from this repo with a documented, repeatable command
- [ ] The stock, still-wrapped game loads it under Proton via `WINEDLLOVERRIDES`, and the log shows it was loaded
- [ ] The log shows the hook point being found by byte pattern after decryption, at an address that matches the unwrapped analysis copy (allowing for relocation)
- [ ] Nothing is hooked from `DllMain`; the wait for decryption is explained in the code
- [ ] The game reaches a Battle from the test save with the DLL installed and behaves as without it
- [ ] Removing the override returns the game to stock
