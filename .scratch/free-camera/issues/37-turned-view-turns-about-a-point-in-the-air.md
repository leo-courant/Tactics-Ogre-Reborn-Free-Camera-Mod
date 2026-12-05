# 37: A turned view turns about a point in the air

**What to build:** A turned view turns about a point on the map, so that panning on a turned view keeps the camera's target on the ground, and Reset Camera always lands over the map.

Found in ticket 22 (2026-11-29).

**Blocked by:** 22

**Status:** needs-triage

## What happens

- The game keeps its eye on a plane 50 units from the world origin along the stock forward, so its target is always on a plane square to the stock forward (docs/camera-code.md, "The left stick's pan"). Its own pans and chases slide the target along that plane.
  - In the stock view that's invisible: moving the target along the stock view ray changes nothing on screen.
- The mod turns the view about the game's target (ADR 0002). Once the target has slid off the ground, the turned view turns about a point in the air.
- A screen-up pan on a turned view has to move the target across that plane. That lifts the target off the ground: by twice the shift at 180°, and more toward 110° and 250°, where the turned view sees the plane edge-on.
- Seen in the game at 180°: holding up for 0.9 s lifted the target 20 units. Reset Camera then showed only sky in the Default View, until a pan brought the map back (about 1 s of stick). Screenshot: `analysis/harness/t22-fix2-after-reset.png`.
- A view step into a Bird's-eye View from a lifted target also starts on sky (`analysis/harness/t22-fix2-bird-start.png`).
- Cursor chases (mode 3) leave the target slightly off the cursor along the stock ray too, so even without panning a turned view may not turn exactly about the cursor. Not measured.

## Idea

Turn the view about the point where the stock view ray through the target meets the ground, not about the target itself.

- At rest on the cursor that's the same point, so nothing changes there.
- A pan would then move that ground point by exactly the shift on the turned screen. The ground is seen at the same slant from every Yaw Offset, so it never goes edge-on, and the target can't float.
- This changes ADR 0002's "turned about the look-at target", so it needs a decision.
- Open: which height is "the ground". The cursor's height? A height taken when the game places the camera? A ray cast into the map, which would jump at cliffs?

## Acceptance (draft)

- [ ] Pan up, down, left and right at 90°, 180° and 270°, then Reset Camera: the Default View is over the map
- [ ] At rest on the cursor nothing changes from today
- [ ] Nothing changes at Yaw Offset 0
