#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the map mesh's group draw by pattern and hooks it so the game draws
 * the Hidden Sides too (hidden_sides_hook.c). Call once, after decryption. */
void hidden_sides_install(uint8_t *exe_base, code_range text);
