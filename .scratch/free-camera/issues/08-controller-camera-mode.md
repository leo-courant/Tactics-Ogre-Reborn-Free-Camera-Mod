# 08: Controller Camera Mode

**What to build:** The controller controls from the design. Holding L2 while the game is Awaiting Input enters Camera Mode: the right stick left and right gives free Yaw with no snapping, right stick up and down uses the game's own zoom, the left stick does nothing, and the game receives no input at all while L2 is held. Letting go of L2, or the game no longer Awaiting Input, returns to Gameplay Mode and keeps the Yaw Offset. L3 does Reset Camera at any time. If 02 found that the game uses L2 or L3 in a Battle, the defaults fall back as agreed: another free button for Camera Mode, and L2 + L3 for Reset Camera.

**Blocked by:** 07

**Status:** ready-for-agent

- [ ] Holding L2 while Awaiting Input lets the right stick turn the camera smoothly, at any angle
- [ ] Right stick up and down zooms with the game's own zoom while in Camera Mode
- [ ] No button, stick or trigger press reaches the game while in Camera Mode
- [ ] Holding L2 when the game is not Awaiting Input does nothing, and L2 goes to the game as normal
- [ ] If the game stops Awaiting Input while L2 is held, Camera Mode ends and the Yaw Offset stays
- [ ] Reset Camera works from L3 (or the agreed fallback) in both modes
- [ ] In Gameplay Mode, every input behaves as in the unmodded game
