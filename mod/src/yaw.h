#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds View build and the battle camera by pattern and hooks View build so
 * the view turns by the Yaw Offset (yaw.c). Call once, after decryption. */
void yaw_install(uint8_t *exe_base, code_range text);
