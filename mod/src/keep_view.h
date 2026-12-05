#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the left stick's pan and the game's keep-a-point-on-screen code by
 * pattern and makes the camera moves they make follow the turned screen
 * (keep_view.c, ticket 22). Call once, after decryption. */
void keep_view_install(uint8_t *exe_base, code_range text);
