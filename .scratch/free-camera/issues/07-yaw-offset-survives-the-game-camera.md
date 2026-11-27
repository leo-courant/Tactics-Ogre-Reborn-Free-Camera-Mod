# 07: Yaw Offset survives the game's camera

**What to build:** The Yaw Offset stays applied whenever the game moves the camera by itself during a Battle: snap-backs to the Default View, the camera following an action or attack, and any automatic view switches found in 02. A Reset Camera happens automatically at the start of each Battle. Story scenes inside a Battle show the Default View, and the player's Yaw Offset comes back when control returns. How the Yaw Offset applies in Bird's-eye View is decided with the user using 02's findings (design question Q29), then built.

**Blocked by:** 06

**Status:** ready-for-agent

- [ ] After a snap-back, an action or an attack camera move, the view returns to the player's Yaw Offset
- [ ] Each Battle starts with a Yaw Offset of zero
- [ ] Story scenes inside a Battle play in the Default View, and the Yaw Offset is restored afterwards
- [ ] The user has decided the Bird's-eye View behaviour, and it is recorded in `GLOSSARY.md` or an ADR
- [ ] That Bird's-eye View behaviour works in game
- [ ] The Yaw Offset carries over from turn to turn
