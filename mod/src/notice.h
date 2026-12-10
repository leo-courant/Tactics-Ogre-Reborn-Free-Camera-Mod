#pragma once

#include <stdint.h>

#include "scan.h"

/* The Version Notice (ticket 83): "Free Camera <version>" in the screen's top
 * left corner from the game's first frame until the title screen is left, or,
 * when parts of the mod are off (parts.h), "... N parts off, the game may have
 * updated. See tor-free-camera.log" until the first Battle starts. Call once,
 * after decryption, after every other part's install (it counts their parts
 * off at the first frame). */
void notice_install(uint8_t *exe_base, code_range text);
