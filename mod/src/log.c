#include <stdarg.h>
#include <stdio.h>
#include <windows.h>

#include "log.h"

static wchar_t log_path[MAX_PATH];
static wchar_t mod_dir[MAX_PATH];

int mod_file_path(const wchar_t *name, wchar_t *out, int size)
{
    if (!mod_dir[0] || lstrlenW(mod_dir) + lstrlenW(name) + 1 > size)
        return 0;
    lstrcpyW(out, mod_dir);
    lstrcatW(out, name);
    return 1;
}

void log_open(void *self_module)
{
    DWORD n = GetModuleFileNameW((HMODULE)self_module, log_path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        log_path[0] = 0;
        return;
    }
    wchar_t *slash = log_path;
    for (wchar_t *p = log_path; *p; p++)
        if (*p == L'\\' || *p == L'/')
            slash = p + 1;
    if ((slash - log_path) + 20 >= MAX_PATH) {
        log_path[0] = 0;
        return;
    }
    lstrcpynW(mod_dir, log_path, (int)(slash - log_path) + 1);
    lstrcpyW(slash, L"tor-free-camera.log");
    HANDLE h = CreateFileW(log_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
}

void log_line(const char *fmt, ...)
{
    if (!log_path[0])
        return;
    char buf[1024];
    SYSTEMTIME t;
    GetLocalTime(&t);
    int n = snprintf(buf, sizeof buf, "%02u:%02u:%02u.%03u ", t.wHour, t.wMinute, t.wSecond,
                     t.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    int m = vsnprintf(buf + n, sizeof buf - n - 2, fmt, ap);
    va_end(ap);
    if (m < 0)
        m = 0;
    if (m > (int)(sizeof buf) - n - 3)
        m = (int)(sizeof buf) - n - 3;
    n += m;
    buf[n++] = '\r';
    buf[n++] = '\n';
    HANDLE h = CreateFileW(log_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD written;
    WriteFile(h, buf, (DWORD)n, &written, NULL);
    CloseHandle(h);
}
