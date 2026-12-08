#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the left stick's pan, the game's keep-a-point-on-screen code, the
 * cursor following and the view step's clamp by pattern and makes the camera
 * moves they make follow the turned screen (keep_view.c, tickets 22, 41 and
 * 43). Call once, after decryption. Returns 0 if any of them is off (ticket 84). */
int keep_view_install(uint8_t *exe_base, code_range text);

/* Ticket 72: a turn about the cursor moves the middle of the screen of the
 * battle camera's view (turned by the rotation m) from `from` to `to`, both at
 * the pivot's height. Cuts `to` so the middle's line of sight keeps meeting
 * the map, as ticket 68 cuts a pan (an `to` already off the map may come
 * closer or keep its distance). Returns 1 if `to` was changed. */
int keep_view_turn_outline(const uint8_t *cam, const float m[9], const float from[3], float to[3]);
