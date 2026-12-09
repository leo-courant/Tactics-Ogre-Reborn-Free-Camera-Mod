#pragma once

#include <stdint.h>

#include "scan.h"

/* Finds the sprite bank by pattern (facing.c), and the cursor hand's sprite.
 * Call once, after decryption. Returns 0 if the bank isn't found. */
int facing_install(uint8_t *exe_base, code_range text);

/* Whether facing_install found the cursor hand (an extra, ticket 84: without
 * it the hand is mirrored at 90 and 270 degrees). */
int facing_hand_found(void);

/* Makes unit sprites show their facing for this Yaw Offset; 0 restores the
 * game's own tables exactly. Call from the game's thread, once or more a frame. */
void facing_update(float yaw_degrees);

/* How many times facing_update has rewritten a direction table. A change
 * means a sprite may now find another entry for its direction; one that
 * doesn't look its table up again keeps the old one (map_objects.c). */
unsigned facing_table_writes(void);
