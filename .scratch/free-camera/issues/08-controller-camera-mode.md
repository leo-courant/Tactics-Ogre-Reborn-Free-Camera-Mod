# 08: Controller Camera Mode

**What to build:** The controller controls, as decided after 02 (see Comments).

Holding L2 while the game is Awaiting Input enters Camera Mode. In Camera Mode:
- A flick of the right stick left or right does a Quarter Turn, animated about as fast as the game's own view steps.
- Holding the stick left or right does a Free Turn, which settles onto the nearest Quarter Angle if let go close to one.
- Right stick up and down steps the game's own zoom.
- L3 does Reset Camera.
- The left stick does nothing, and the game receives no input at all.

A quick tap of L2 with nothing else pressed still reaches the game as an ordinary L2 press, so the Chariot Tarot keeps working. Letting go of L2, or the game no longer Awaiting Input, returns to Gameplay Mode and keeps the Yaw Offset.

**Blocked by:** 07

**Status:** done (2026-11-28), accepted by the user on review

- [x] Holding L2 while Awaiting Input and flicking the right stick left or right turns the camera one Quarter Turn per flick, all the way round
- [x] Holding the right stick turns the camera smoothly to any angle; letting go near a Quarter Angle settles onto it, and letting go elsewhere stays put
- [x] Right stick up and down steps the game's own zoom while in Camera Mode
- [x] L3 in Camera Mode does Reset Camera; L3 in Gameplay Mode still toggles battle speed
- [x] No button, stick or trigger press reaches the game while in Camera Mode
- [x] A quick tap of L2 reaches the game as an L2 press, with no noticeable delay in use; holding L2 does not
- [x] Holding L2 when the game is not Awaiting Input does nothing, and L2 goes to the game as normal
- [x] If the game stops Awaiting Input while L2 is held, Camera Mode ends and the Yaw Offset stays
- [x] In Gameplay Mode, every input behaves as in the unmodded game

## Result (2026-11-28)

Review page (private artifact): https://claude.ai/artifact/S2nVcfvHZBTHM9Qc5RAyYg. How it works: the comment at the top of `mod/src/camera_mode.c`; the game's side is in `docs/camera-code.md` ("Pad input and Awaiting Input"). Captures in `analysis/harness/` (gitignored): `t08-game-step.mp4` (the game's own right-stick step, Gameplay Mode), `t08-flicks.mp4`, `t08-free.mp4`, `t08-zoom-reset.mp4`, `t08-end-turn.mp4`; pad-table samples `t08-padtable*.txt` (taken with `inwatch.py` there); the mod's log is `t08-mod.log`.

- **The pad:** the game reads it only through `XInputGetState` (one import slot, two callers). The mod redirects the slot and filters each pad's state.
- **Awaiting Input:** the game's per-frame camera input `0x3a7cc0` ran within the last 0.1 s. Seen running in the command ring, unit browsing (LB/RB), picking a destination and the facing choice; never during AI turns, actions or dialogue.
- **Controls:** a flick (let go within 0.2 s) is an eased 0.3 s Quarter Turn to the next Quarter Angle, and flicks chain. A hold is a Free Turn (up to 120°/s), settling onto a Quarter Angle within 10°. Stick right turns the view the way the game's own step to the right Bird's-eye View does (a falling Yaw Offset; checked against −45°). A push mostly up or down passes that axis alone, so the game steps its zoom. L3 eases to 0°.
- **In the game:** four flicks went 270, 180, 90, 0. A Free Turn stopped at 290° and stayed; let go at 6°, it settled on 0°. Zoom stepped in and out. L3 reset 270° to 0° without touching battle speed; in Gameplay Mode L3 still toggled it. With A, Start, D-pad, left stick, RT, LB and Back pressed in Camera Mode, the game's pad table stayed neutral and the screen was unchanged. A held A stayed hidden after L2 was let go, until released.
- **L2:** an 80 ms tap reached the game as 82 ms of full L2 right after the release; 0.3 s and 0.7 s holds never did. During the AI turn, L2 went straight through. Ending the turn (by keyboard) with L2 held ended Camera Mode, and 270° stayed through the AI turn.
- **Saves:** byte-identical; game folder stock again.
- **Not tested:** the tap's effect in the game itself (the Chariot Tarot isn't unlocked at the test save, so the press was checked at the pad table); a second pad.

### Open

- The keyboard still reaches the game in Camera Mode, and the debug keys `[ ] \` remain. Ticket 10 covers keyboard and mouse.
- The tap reaches the game when L2 is let go, so it is late by the tap's length (67–83 ms here). For the user to judge in play.

## Comments

**2026-11-27, controls decided (user):** go with the hybrid. 02 found that the game uses both L2 (Chariot Tarot) and L3 (battle speed) in a Battle, and leaves no pad button free. So everything camera-related happens while L2 is held, and a quick L2 tap passes through to the game.

The everyday move is a Quarter Turn, because:
- hidden squares behind walls are the problem on any map with height;
- the game's art assumes a diagonal grid;
- the mapping for Camera-relative Input is exact at Quarter Angles.

The Free Turn stays for the odd angle that no Quarter Angle gives. The decision only shapes this ticket and 10; 03–07 are the same either way. If 05 shows that in-between angles look bad, Free Turn can be dropped or limited without touching the rest.
- 2026-11-28 (user, on the review page): accepted as shown, including the L2 tap timing and the turn speeds.
