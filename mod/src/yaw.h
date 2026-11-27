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
