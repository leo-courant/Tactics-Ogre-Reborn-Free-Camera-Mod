#pragma once

#include <stdint.h>

#include "scan.h"

/* The point a turned view turns about (ground.c, ticket 37), and the turn
 * about the cursor (ticket 72). */

/* Finds the battle object, where the game keeps the cursor's cell (ticket
 * 72). Call once, after decryption. Without it every turn is about the
 * middle of the screen, as before ticket 72. */
void ground_install(uint8_t *exe_base, code_range text);

/* What ground_pivot found. */
enum {
    PIVOT_TARGET = 0, /* the camera's target, as before ticket 37 */
    PIVOT_GROUND = 1, /* after a pan: on the line of sight at a kept ground height */
    PIVOT_EASING = 2, /* the game moved the camera: on the line of sight, moving with the target, easing to it */
};

/* Once a frame, with the battle camera, how far its view is turned and tilted
 * now (degrees; both 0: the game's own view), the seconds since the last
 * frame, and whether the frame's view is the battle camera's, wholly turned
 * (no ease between cameras): keeps the pivot's state. During a player's turn
 * it moves the battle camera itself, as a pan would (ticket 72). */
void ground_frame(uint8_t *cam, float turn, float tilt, float dt, int settled);

/* Out of a Battle: back to the target, so the next map starts afresh. */
void ground_reset(void);

/* The left stick's pan moved the battle camera this frame (keep_view.c). */
void ground_note_pan(void);

/* The player changed the Tilt (camera_mode.c, kbm.c; ticket 65). */
void ground_note_tilt(void);

/* The player turns the view (about_cursor 1: a Free Turn's step, a Quarter
 * Turn, a flick) or Reset Camera starts (0). Call before the turn is made
 * (camera_mode.c; ticket 72). */
void ground_note_turn(int about_cursor);

/* The point a turned view of the battle camera turns about, in out, and which
 * kind it is. PIVOT_TARGET (out unset) when the view turns about the target:
 * no pan since the game last moved the camera, no map, not looking down, or
 * the camera's target isn't the one the frame's view last showed (the game
 * trying out cameras within a frame). */
int ground_pivot(const uint8_t *cam, float out[3]);
