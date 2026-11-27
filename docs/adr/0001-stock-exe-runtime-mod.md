# The mod runs against the stock, DRM-wrapped exe

The game's code ships encrypted inside Steam's SteamStub wrapper. We remove the wrapper only from a local copy kept out of git, and use that copy only for analysis (finding functions and data to hook). The shipped mod is a proxy DLL loaded by the unmodified game, which finds its hook points in memory after the wrapper has decrypted the code. Players never unwrap or replace the exe, so the mod stays legal to publish, ships no game code, and is more likely to survive game updates.

## Consequences

- Hooks cannot be installed from `DllMain`: at that point the code is still encrypted. The mod must wait until the wrapper has handed control to the game.
- Addresses found in the unwrapped copy are only analysis aids. The mod locates code by byte-pattern search, not by fixed addresses.
