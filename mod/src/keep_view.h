#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the left stick's pan, the game's keep-a-point-on-screen code, the
 * cursor following and the view step's clamp by pattern and makes the camera
 * moves they make follow the turned screen (keep_view.c, tickets 22, 41 and
 * 43). Call once, after decryption. */
void keep_view_install(uint8_t *exe_base, code_range text);
