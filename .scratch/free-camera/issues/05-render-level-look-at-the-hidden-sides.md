# 05: Render-level look at the hidden sides

**What to build:** A throwaway experiment to learn early whether the maps hold up when seen from other sides. Rotate the view in the Direct3D 11 shader constants on 3 to 4 different maps at about 45°, 90° and 180° of Yaw, and capture what the player would see. This is not the shipped approach; it only answers whether the back sides of maps are modelled and textured, and whether unit sprites and the wall see-through effect survive.

**Blocked by:** 03

**Status:** ready-for-agent

- [ ] Screenshots of 3 to 4 maps at about 45°, 90° and 180° Yaw
- [ ] A verdict on whether the hidden sides of terrain and buildings are modelled and textured
- [ ] Notes on how unit sprites and the wall see-through effect behave at those angles
- [ ] A clear go, caution or no-go on visual feasibility, shared with the user before 06 starts
- [ ] The experiment code is kept out of the shipped mod
