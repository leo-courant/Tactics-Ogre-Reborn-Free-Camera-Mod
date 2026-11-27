# 04: Locate the battle camera state

**What to build:** Find where the game keeps its battle camera, so the mod can add a Yaw Offset through the game's own camera. Locate the camera's angle, target and zoom values in memory by watching them change while stepping Preset Views and zooming; trace the code that writes them each frame and the code that snaps the view back; and pick byte patterns for the hooks the mod will need. Then decide between turning the game's camera and rotating at render level, and record that as ADR 0002.

**Blocked by:** 02, 03

**Status:** ready-for-agent

- [ ] The memory location and meaning of the camera's yaw (or equivalent), target point and zoom are documented, with how they were confirmed
- [ ] Writing a changed yaw value in a running Battle visibly turns the view, shown in a screenshot
- [ ] The function(s) that compute the camera each frame and that snap it back are identified in the analysis copy
- [ ] Byte patterns for each hook point are recorded and found uniquely in the running game
- [ ] ADR 0002 records game camera or render level, and why
- [ ] If this proves too big for one session, split it into "find the values" and "find the code" before continuing
