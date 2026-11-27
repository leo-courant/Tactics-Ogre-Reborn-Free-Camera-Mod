#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the unit sprite offset code by pattern and points its reference
 * direction at the mod's copy (placement.c). Call once, after decryption. */
void placement_install(uint8_t *exe_base, code_range text);

/* Tells placement.c how far the frame's view was turned (0 = not turned).
 * Call each time the frame camera builds the frame's view. */
void placement_view_turned(float degrees);
