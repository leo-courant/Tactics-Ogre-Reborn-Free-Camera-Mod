#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds View build and the battle camera by pattern and hooks View build so
 * the view turns by the Yaw Offset (yaw.c). Call once, after decryption. */
void yaw_install(uint8_t *exe_base, code_range text);

/* The player's Yaw Offset in degrees, [0, 360). */
float yaw_offset_degrees(void);

/* How far the frame's view was actually turned when it was last built, in
 * degrees [0, 360): the Yaw Offset in the Default View, the nearest Quarter
 * Angle in a Bird's-eye View, 0 when the view comes from another camera. */
float yaw_view_degrees(void);

/* How far View build turns this camera object's view right now, in degrees
 * [0, 360): 0 for a camera that isn't turned (ticket 22). */
float yaw_camera_turn(const uint8_t *cam);

/* Whether View build turns this camera's view about a point on the ground
 * (ticket 37: the battle camera, once a map is loaded), and that point. Else
 * it turns about the look-at target. */
int yaw_ground_pivot(const uint8_t *cam, float out[3]);

/* The frame's view as last built: the unit vector from the look-at target
 * toward the eye, turned as the view was (ticket 21). Returns 0 before the
 * first frame. */
int yaw_frame_to_eye(float out[3]);

/* Turning the Yaw Offset (ticket 08). The turn shows from the next frame. */

/* Turns it by degrees at once (a Free Turn's step); stops any eased turn. */
void yaw_turn_by(float degrees);

/* Turns it by degrees, eased over about the game's own view step (0.3 s for
 * a quarter). Added to an eased turn in progress, so flicks chain. */
void yaw_animate_by(float degrees);

/* Eases it the short way round to degrees (settling, Reset Camera). */
void yaw_animate_to(float degrees);

/* Where the Yaw Offset is heading: the end of the eased turn in progress,
 * else the offset itself, in [0, 360). */
float yaw_target_degrees(void);

/* Whether an eased turn is in progress. */
int yaw_animating(void);
