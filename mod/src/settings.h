#pragma once

#include <stdint.h>

/* The player's settings, from tor-free-camera.ini next to the DLL (ticket 10).
 * A missing file is written with commented defaults; a bad or missing entry
 * keeps its default and the log says why. The file is read again whenever it
 * changes, so edits take effect in the running game. */

/* Controller bindings are XINPUT_GAMEPAD button bits, plus these two for the
 * triggers. */
#define PAD_LT 0x10000u
#define PAD_RT 0x20000u

typedef struct {
    float stick_turn_speed; /* Free Turn, degrees a second at full tilt */
    float mouse_turn_speed; /* Free Turn, degrees per pixel of mouse movement */
    float settle_degrees;   /* a Free Turn let go this near a Quarter Angle settles on it; 0 never */
    int invert_stick_turn, invert_mouse_turn, invert_stick_zoom, invert_wheel_zoom;

    uint32_t pad_camera_mode, pad_reset_camera; /* button bits (one each) */
    int pad_left_stick;                          /* 1: the left stick turns and zooms */

    /* Windows virtual-key codes (VK_MBUTTON, VK_XBUTTON1/2 for mouse buttons); 0 = unbound. */
    int key_camera_mode, key_turn_left, key_turn_right, key_reset_camera;
} settings;

/* The settings in effect. Never NULL. */
const settings *settings_get(void);

/* Reads the file, writing the defaults first if it is missing. Call once. */
void settings_load(void);

/* Reads the file again if it changed. Checks at most once a second; cheap. */
void settings_poll(void);
