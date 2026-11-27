# 17: Camera Mode for DirectInput controllers

**What to build:** Camera Mode for controllers the game reads through DirectInput rather than XInput (for example a DualShock or DualSense without Steam Input). Found in ticket 10: the game's `DirectInput8Create` setup (0x0b73a7 in the analysis copy) enumerates game controllers (class 4) and gives them the joystick data format, so their input never passes the mod's `XInputGetState` filter (ticket 08).

**Blocked by:** 10

**Status:** needs-triage

- [ ] Find out whether Steam Input under Proton already presents these pads as XInput (if so, this may be moot)
- [ ] If not: with such a pad, Camera Mode works as on an Xbox pad, and nothing else reaches the game while it's on
