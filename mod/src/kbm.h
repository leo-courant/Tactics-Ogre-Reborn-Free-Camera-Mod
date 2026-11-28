#pragma once

#include <stdint.h>

/* Keyboard and mouse Camera Mode (kbm.c, ticket 10). */

/* Redirects the exe's PeekMessageW and GetCursorPos imports. Call once,
 * after decryption. */
void kbm_install(uint8_t *exe_base);

/* Once a frame, from the pad poll (camera_mode.c): acts on the keys and the
 * mouse. awaiting: whether the game is Awaiting Input. */
void kbm_tick(double now, float dt, int awaiting);

/* Whether the keyboard's Camera Mode is on (the pad is then kept neutral). */
int kbm_camera_mode(void);
