#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the game's camera input by pattern, hooks it to tell when the game is
 * Awaiting Input, and redirects the XInputGetState import the pad poll calls,
 * so the controller's Camera Mode works (camera_mode.c). pad_poll is the pad
 * poll function's address. Call once, after decryption, yaw_install and
 * settings_load. */
void camera_mode_install(uint8_t *exe_base, code_range text, uint8_t *pad_poll);

/* Camera actions, shared by the controller and the keyboard and mouse. `by`
 * names the device for the log. "Right" is the way the game's own right-stick
 * view step turns. */
void camera_quarter_turn(int right, const char *by); /* eased, to the next Quarter Angle */
void camera_free_turn(float degrees_right);          /* a Free Turn's step, at once */
void camera_free_turn_end(const char *by);           /* a Free Turn let go: logs where it rests */
void camera_reset(const char *by);                   /* Reset Camera, eased */
void camera_zoom_step(int in);                       /* one step of the game's zoom, next frame */
