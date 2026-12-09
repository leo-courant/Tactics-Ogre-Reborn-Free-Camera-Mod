/* settingstest: runs the mod's settings code (mod/src/settings.c, log.c) in a
 * plain exe under Wine, for tools/settingstest/run.py (ticket 85).
 *
 *   settingstest.exe              settings_load, then print the settings
 *   settingstest.exe watch SECS   settings_load, then settings_poll every 0.1 s
 *                                 for SECS seconds, as the mod's frame loop does
 *
 * The files are the exe's neighbours, as the DLL's are in the game folder:
 * tor-free-camera.ini and tor-free-camera.log. Built with -I pointing at the
 * mod sources to test (mod/src, or an older copy for comparison). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "log.h"
#include "settings.h"

int main(int argc, char **argv)
{
    log_open(NULL); /* NULL: the exe's own folder */
    settings_load();
    if (argc > 2 && !strcmp(argv[1], "watch")) {
        DWORD end = GetTickCount() + (DWORD)(atof(argv[2]) * 1000);
        while ((int)(end - GetTickCount()) > 0) {
            settings_poll();
            Sleep(100);
        }
    }
    const settings *s = settings_get();
    printf("stick_turn_speed=%g mouse_turn_speed=%g flick_quarter_turn=%d stick_tilt_speed=%g "
           "mouse_tilt_speed=%g invert_stick_turn=%d invert_mouse_turn=%d invert_stick_tilt=%d "
           "invert_mouse_tilt=%d invert_dpad_zoom=%d invert_wheel_zoom=%d pad_camera_mode=%#x "
           "pad_reset_camera=%#x pad_left_stick=%d key_camera_mode=%#x key_turn_left=%#x "
           "key_turn_right=%#x key_reset_camera=%#x\n",
           (double)s->stick_turn_speed, (double)s->mouse_turn_speed, s->flick_quarter_turn,
           (double)s->stick_tilt_speed, (double)s->mouse_tilt_speed, s->invert_stick_turn, s->invert_mouse_turn,
           s->invert_stick_tilt, s->invert_mouse_tilt, s->invert_dpad_zoom, s->invert_wheel_zoom,
           s->pad_camera_mode, s->pad_reset_camera, s->pad_left_stick, s->key_camera_mode, s->key_turn_left,
           s->key_turn_right, s->key_reset_camera);
    return 0;
}
