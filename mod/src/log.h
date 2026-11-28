#pragma once

/* The mod's log, tor-free-camera.log next to the DLL (so in the game folder).
 * log_open truncates it; each log_line appends one line and closes the file, so
 * the log survives a crash. */
void log_open(void *self_module);
void log_line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* out = the DLL's folder + name (e.g. L"tor-free-camera.ini"). Returns 0 if it
 * doesn't fit or log_open hasn't run. */
#include <wchar.h>
int mod_file_path(const wchar_t *name, wchar_t *out, int size);
