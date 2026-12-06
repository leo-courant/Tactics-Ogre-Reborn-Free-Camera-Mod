#pragma once

#include <stdint.h>

/* The point a turned view turns about (ground.c, ticket 37). */

/* Once a frame, with the battle camera, how far its view is turned now, and
 * the seconds since the last frame: keeps the ground height. */
void ground_frame(const uint8_t *cam, float turn, float dt);

/* Out of a Battle: forget the height, so the next map starts afresh. */
void ground_reset(void);

/* The left stick's pan moved the battle camera this frame (keep_view.c). */
void ground_note_pan(void);

/* The point a turned view of the battle camera turns about: where the game's
 * line of sight through its target meets the ground height. Returns 0 when
 * there is none yet (no map, or not looking down), or when the camera's
 * target isn't the one the frame's view last showed (the game trying out
 * cameras within a frame); then the view turns about the target, as before
 * ticket 37. */
int ground_pivot(const uint8_t *cam, float out[3]);
