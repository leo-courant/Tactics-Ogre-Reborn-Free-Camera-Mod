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

**Status:** ready-for-agent

- [ ] Holding L2 while Awaiting Input and flicking the right stick left or right turns the camera one Quarter Turn per flick, all the way round
- [ ] Holding the right stick turns the camera smoothly to any angle; letting go near a Quarter Angle settles onto it, and letting go elsewhere stays put
- [ ] Right stick up and down steps the game's own zoom while in Camera Mode
- [ ] L3 in Camera Mode does Reset Camera; L3 in Gameplay Mode still toggles battle speed
- [ ] No button, stick or trigger press reaches the game while in Camera Mode
- [ ] A quick tap of L2 reaches the game as an L2 press, with no noticeable delay in use; holding L2 does not
- [ ] Holding L2 when the game is not Awaiting Input does nothing, and L2 goes to the game as normal
- [ ] If the game stops Awaiting Input while L2 is held, Camera Mode ends and the Yaw Offset stays
- [ ] In Gameplay Mode, every input behaves as in the unmodded game

## Comments

**2026-11-27, controls decided (user):** go with the hybrid. 02 found that the game uses both L2 (Chariot Tarot) and L3 (battle speed) in a Battle, and leaves no pad button free. So everything camera-related happens while L2 is held, and a quick L2 tap passes through to the game.

The everyday move is a Quarter Turn, because:
- hidden squares behind walls are the problem on any map with height;
- the game's art assumes a diagonal grid;
- the mapping for Camera-relative Input is exact at Quarter Angles.

The Free Turn stays for the odd angle that no Quarter Angle gives. The decision only shapes this ticket and 10; 03–07 are the same either way. If 05 shows that in-between angles look bad, Free Turn can be dropped or limited without touching the rest.
