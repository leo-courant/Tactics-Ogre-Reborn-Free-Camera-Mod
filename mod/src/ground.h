#pragma once

#include <stdint.h>

/* The point a turned view turns about (ground.c, ticket 37). */

/* What ground_pivot found. */
enum {
    PIVOT_TARGET = 0, /* the camera's target, as before ticket 37 */
    PIVOT_GROUND = 1, /* after a pan: on the line of sight at a kept ground height */
    PIVOT_EASING = 2, /* the game moved the camera: on the line of sight, moving with the target, easing to it */
};

/* Once a frame, with the battle camera, how far its view is turned and tilted
 * now (degrees; both 0: the game's own view), and the seconds since the last
 * frame: keeps the pivot's state. */
void ground_frame(const uint8_t *cam, float turn, float tilt, float dt);

/* Out of a Battle: back to the target, so the next map starts afresh. */
void ground_reset(void);

/* The left stick's pan moved the battle camera this frame (keep_view.c). */
void ground_note_pan(void);

/* The player changed the Tilt (camera_mode.c, kbm.c; ticket 65). */
void ground_note_tilt(void);

/* The point a turned view of the battle camera turns about, in out, and which
 * kind it is. PIVOT_TARGET (out unset) when the view turns about the target:
 * no pan since the game last moved the camera, no map, not looking down, or
 * the camera's target isn't the one the frame's view last showed (the game
 * trying out cameras within a frame). */
int ground_pivot(const uint8_t *cam, float out[3]);
