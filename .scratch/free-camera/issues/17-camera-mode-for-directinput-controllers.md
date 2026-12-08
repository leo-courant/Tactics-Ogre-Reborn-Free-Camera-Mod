# 17: Camera Mode for DirectInput controllers

**What to build:** Camera Mode for controllers the game reads through DirectInput rather than XInput (for example a DualShock or DualSense without Steam Input). Found in ticket 10: the game's `DirectInput8Create` setup (0x0b73a7 in the analysis copy) enumerates game controllers (class 4) and gives them the joystick data format, so their input never passes the mod's `XInputGetState` filter (ticket 08).

**Blocked by:** 10

**Status:** needs-info (2026-12-07): the user tries the DualSense at the very end, when they play the game themselves; don't ask before then

- [ ] Find out whether Steam Input under Proton already presents these pads as XInput (if so, this may be moot)
- [ ] If not: with such a pad, Camera Mode works as on an Xbox pad, and nothing else reaches the game while it's on

## Comments

- 2026-12-06, the user: "for 17 i have a ps5 dualsense". Asked of the user: with the mod installed and the DualSense connected, start a Battle, hold L2 and push the right stick left or right. If the view turns, Steam Input already presents the pad as XInput and this ticket is moot (wontfix). If it doesn't, the ticket is real and becomes ready-for-agent.
- 2026-12-07, the user: "i will do the dual sense at the end when i play it myself. i dont want to do this when so much is left to do regardless". Parked until the end, beside ticket 56.
- 2026-12-08 (release grilling, Q11 and Q20): this ticket doesn't block the release. Ticket 92's play test on Bazzite with the DualSense settles it: Camera Mode with Steam Input on (Steam's default), then with Steam Input off for the game. Works both ways: wontfix. Only "off" fails: the README's known limit and the mod page's FAQ entry ("turn Steam Input on") stay, and this ticket stays open for later.
