#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the draw-list queue, the map object vtable and the sprite's
 * set-direction by pattern, and hooks the queue (map_objects.c). Call once,
 * after decryption and after facing_install. */
void map_objects_install(uint8_t *exe_base, code_range text);
