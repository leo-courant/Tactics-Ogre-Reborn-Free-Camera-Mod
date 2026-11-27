#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the game's camera input by pattern, hooks it to tell when the game is
 * Awaiting Input, and redirects the XInputGetState import the pad poll calls,
 * so holding L2 enters Camera Mode (camera_mode.c). pad_poll is the pad poll
 * function's address. Call once, after decryption and after yaw_install. */
void camera_mode_install(uint8_t *exe_base, code_range text, uint8_t *pad_poll);
