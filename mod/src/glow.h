#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the effect renderer's quad call by pattern and hooks it, so an effect
 * the map hides from a turned view fades out (glow.c, ticket 21). Call once,
 * after decryption, after yaw_install and hidden_sides_install. */
void glow_install(uint8_t *exe_base, code_range text);
