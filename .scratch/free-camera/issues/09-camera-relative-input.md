# 09: Camera-relative Input

**What to build:** Cursor movement follows the screen at any Yaw Offset: pressing up moves the cursor up the screen, whatever the camera's angle, on both the D-pad and the keyboard. At a Yaw Offset of zero, movement is exactly as in the unmodded game.

**Blocked by:** 06

**Status:** ready-for-agent

- [ ] At Yaw Offsets of about 45°, 90°, 180° and 270°, each direction moves the cursor in that direction on screen
- [ ] Between grid-aligned angles, each direction picks the grid neighbour closest to that screen direction, consistently
- [ ] Works for the D-pad and for the keyboard cursor keys
- [ ] At a Yaw Offset of zero, cursor movement is unchanged from the unmodded game
- [ ] Menus and other non-cursor uses of the directions are unaffected
