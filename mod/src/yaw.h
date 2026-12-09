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
 * [0, 360): 0 for a camera that isn't turned (ticket 22). The yaw only. */
float yaw_camera_turn(const uint8_t *cam);

/* How far View build tilts this camera's view further down than the game
 * does, in degrees: 0 at the Default View's own 30, and in a Bird's-eye View
 * (ticket 65). */
float yaw_camera_tilt(const uint8_t *cam);

/* The same for the frame's view as last built (yaw_view_degrees' tilt). */
float yaw_view_tilt(void);

/* The whole rotation View build gives this camera's view about its pivot
 * (the tilt, then the yaw), as a row-major 3x3 matrix in m. Returns 0, m
 * untouched, when the view is the game's own: no turn and no tilt. */
int yaw_camera_rotation(const uint8_t *cam, float m[9]);

/* Whether View build turns this camera's view about a point other than its
 * look-at target (ticket 37: the battle camera after a pan), that point, and
 * which kind (ground.h's PIVOT_*). PIVOT_TARGET: about the target. */
int yaw_ground_pivot(const uint8_t *cam, float out[3]);

/* The battle camera object (slot 0 of the game's camera array), or NULL
 * before yaw_install found it. */
const uint8_t *yaw_battle_camera(void);

/* Whether a Battle is on (the battle camera's active flag, whose rise the log
 * calls Battle start): 1 or 0, or -1 when the battle camera wasn't found
 * (ticket 83's Version Notice). */
int yaw_battle_on(void);

/* While on, View build builds the battle camera's view as stock, unturned
 * (yaw_camera_turn still says how far it would turn). For a measure the mod
 * turns itself (keep_view.c, ticket 43). Same thread, within one call. */
void yaw_hold_stock(int on);

/* The frame's view as last built: the unit vector from the look-at target
 * toward the eye, turned as the view was (ticket 21). Returns 0 before the
 * first frame. */
int yaw_frame_to_eye(float out[3]);

/* Turning the Yaw Offset (ticket 08). The turn shows from the next frame. */

/* Turns it by degrees at once (a Free Turn's step); stops any eased turn. */
void yaw_turn_by(float degrees);

/* Turns it by degrees, eased over about the game's own view step (0.3 s for
 * a quarter). Added to an eased turn in progress, so Quarter Turns chain. */
void yaw_animate_by(float degrees);

/* Eases it the short way round to degrees (a Quarter Turn, Reset Camera). */
void yaw_animate_to(float degrees);

/* Where the Yaw Offset is heading: the end of the eased turn in progress,
 * else the offset itself, in [0, 360). */
float yaw_target_degrees(void);

/* Whether an eased turn is in progress. */
int yaw_animating(void);

/* The Tilt (ticket 65): how far the Default View looks down, in degrees below
 * the horizontal, from the game's own 30 to 45. Kept through Preset View
 * steps: a Bird's-eye View shows as the game's, and the step back to the
 * Default View comes back to the held tilt. */
float yaw_tilt_degrees(void);

/* Tilts it by degrees (positive: further down), within the range, at once.
 * Only while the battle camera is in the Default View at rest; returns 0
 * (nothing changed) otherwise. */
int yaw_tilt_by(float degrees);

/* Eases it to degrees (Reset Camera: 30). */
void yaw_tilt_animate_to(float degrees);
