/* The settings file, tor-free-camera.ini (ticket 10). See settings.h.
 *
 * A plain .ini: [sections], name = value, and comments after ; or #. Names
 * and values are not case-sensitive. Each entry is checked on its own: a bad
 * one keeps its default and is logged, the rest still apply. settle_degrees,
 * gone in ticket 38 and not back with the Free Turn in ticket 64, is skipped
 * without a word: a player's older file may still have it. So is
 * invert_stick_zoom, read as invert_dpad_zoom since the zoom moved to the
 * D-pad (ticket 65). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <xinput.h>

#include "log.h"
#include "settings.h"

static const settings DEFAULTS = {
    .stick_turn_speed = 120.0f,
    .mouse_turn_speed = 0.25f,
    .flick_quarter_turn = 1,
    .stick_tilt_speed = 30.0f,
    .mouse_tilt_speed = 0.1f,
    .pad_camera_mode = PAD_LT,
    .pad_reset_camera = XINPUT_GAMEPAD_LEFT_THUMB,
    .key_camera_mode = VK_TAB,
    .key_turn_left = 'R',
    .key_turn_right = 'T',
    .key_reset_camera = 'F',
};

static settings current;
static int loaded;

const settings *settings_get(void)
{
    return loaded ? &current : &DEFAULTS;
}

/* The default file: mod/tor-free-camera.ini, the same file the release zip
 * ships (tools/package.sh). */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const char DEFAULT_FILE[] = {
#embed "../tor-free-camera.ini"
    , 0};
#pragma clang diagnostic pop

typedef struct {
    const char *name;
    int code;
} name_code;

static const name_code PAD_NAMES[] = {
    {"A", XINPUT_GAMEPAD_A},           {"B", XINPUT_GAMEPAD_B},
    {"X", XINPUT_GAMEPAD_X},           {"Y", XINPUT_GAMEPAD_Y},
    {"LB", XINPUT_GAMEPAD_LEFT_SHOULDER}, {"RB", XINPUT_GAMEPAD_RIGHT_SHOULDER},
    {"LT", PAD_LT},                    {"RT", PAD_RT},
    {"Back", XINPUT_GAMEPAD_BACK},     {"Start", XINPUT_GAMEPAD_START},
    {"L3", XINPUT_GAMEPAD_LEFT_THUMB}, {"R3", XINPUT_GAMEPAD_RIGHT_THUMB},
    {"Up", XINPUT_GAMEPAD_DPAD_UP},    {"Down", XINPUT_GAMEPAD_DPAD_DOWN},
    {"Left", XINPUT_GAMEPAD_DPAD_LEFT}, {"Right", XINPUT_GAMEPAD_DPAD_RIGHT},
    {NULL, 0},
};

static const name_code KEY_NAMES[] = {
    {"None", 0},          {"Tab", VK_TAB},          {"Space", VK_SPACE},
    {"Enter", VK_RETURN}, {"Backspace", VK_BACK},   {"Insert", VK_INSERT},
    {"Delete", VK_DELETE}, {"Home", VK_HOME},       {"End", VK_END},
    {"PageUp", VK_PRIOR}, {"PageDown", VK_NEXT},    {"Up", VK_UP},
    {"Down", VK_DOWN},    {"Left", VK_LEFT},        {"Right", VK_RIGHT},
    {"Minus", VK_OEM_MINUS}, {"Equals", VK_OEM_PLUS}, {"LeftBracket", VK_OEM_4},
    {"RightBracket", VK_OEM_6}, {"Semicolon", VK_OEM_1}, {"Apostrophe", VK_OEM_7},
    {"Comma", VK_OEM_COMMA}, {"Period", VK_OEM_PERIOD}, {"Slash", VK_OEM_2},
    {"Backslash", VK_OEM_5}, {"Backtick", VK_OEM_3}, {"MouseMiddle", VK_MBUTTON},
    {"Mouse4", VK_XBUTTON1}, {"Mouse5", VK_XBUTTON2},
    {NULL, 0},
};

static int lookup(const name_code *t, const char *v, int *out)
{
    for (; t->name; t++)
        if (lstrcmpiA(t->name, v) == 0) {
            *out = t->code;
            return 1;
        }
    return 0;
}

static int key_code(const char *v, int *out)
{
    if (lookup(KEY_NAMES, v, out))
        return 1;
    size_t n = strlen(v);
    char c = (char)(v[0] & ~0x20);
    if (n == 1 && c >= 'A' && c <= 'Z') {
        *out = c;
        return 1;
    }
    if (n == 1 && v[0] >= '0' && v[0] <= '9') {
        *out = v[0];
        return 1;
    }
    if ((v[0] == 'F' || v[0] == 'f') && n >= 2 && n <= 3) {
        int f = atoi(v + 1);
        if (f >= 1 && f <= 12) {
            *out = VK_F1 + f - 1;
            return 1;
        }
    }
    if (n == 7 && _strnicmp(v, "Numpad", 6) == 0 && v[6] >= '0' && v[6] <= '9') {
        *out = VK_NUMPAD0 + (v[6] - '0');
        return 1;
    }
    return 0;
}

static int parse_bool(const char *v, int *out)
{
    if (!lstrcmpiA(v, "true") || !lstrcmpiA(v, "yes") || !lstrcmpiA(v, "1") || !lstrcmpiA(v, "on"))
        return *out = 1, 1;
    if (!lstrcmpiA(v, "false") || !lstrcmpiA(v, "no") || !lstrcmpiA(v, "0") || !lstrcmpiA(v, "off"))
        return *out = 0, 1;
    return 0;
}

static int parse_float(const char *v, float lo, float hi, float *out)
{
    char *end;
    double d = strtod(v, &end);
    if (end == v || *end || d < lo || d > hi)
        return 0;
    *out = (float)d;
    return 1;
}

static char *trim(char *s)
{
    while (*s == ' ' || *s == '\t')
        s++;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n'))
        *--e = 0;
    return s;
}

static int problems;

static void problem(int line, const char *fmt, const char *a, const char *b)
{
    char msg[256];
    snprintf(msg, sizeof msg, fmt, a, b);
    log_line("settings: line %d: %s", line, msg);
    problems++;
}

/* Applies one name = value; returns 0 if the name is unknown. */
static int apply(settings *s, const char *section, const char *name, const char *v, int line)
{
#define IS(sec, n) (!lstrcmpiA(section, sec) && !lstrcmpiA(name, n))
#define BAD(what) (problem(line, "%s: \"%s\" isn't " what "; keeping the default", name, v), 1)
    int i;
    if (IS("camera", "settle_degrees"))
        return 1; /* gone in ticket 38, not back (ticket 64: the view stays where it's let go) */
    if (IS("camera", "stick_turn_speed"))
        return parse_float(v, 1, 1000, &s->stick_turn_speed) || BAD("a speed from 1 to 1000");
    if (IS("camera", "mouse_turn_speed"))
        return parse_float(v, 0.01f, 10, &s->mouse_turn_speed) || BAD("a speed from 0.01 to 10");
    if (IS("camera", "flick_quarter_turn"))
        return parse_bool(v, &s->flick_quarter_turn) || BAD("true or false");
    if (IS("camera", "invert_stick_turn"))
        return parse_bool(v, &s->invert_stick_turn) || BAD("true or false");
    if (IS("camera", "invert_mouse_turn"))
        return parse_bool(v, &s->invert_mouse_turn) || BAD("true or false");
    if (IS("camera", "stick_tilt_speed"))
        return parse_float(v, 1, 1000, &s->stick_tilt_speed) || BAD("a speed from 1 to 1000");
    if (IS("camera", "mouse_tilt_speed"))
        return parse_float(v, 0.01f, 10, &s->mouse_tilt_speed) || BAD("a speed from 0.01 to 10");
    if (IS("camera", "invert_stick_tilt"))
        return parse_bool(v, &s->invert_stick_tilt) || BAD("true or false");
    if (IS("camera", "invert_mouse_tilt"))
        return parse_bool(v, &s->invert_mouse_tilt) || BAD("true or false");
    if (IS("camera", "invert_dpad_zoom") || IS("camera", "invert_stick_zoom")) /* its name until ticket 65 */
        return parse_bool(v, &s->invert_dpad_zoom) || BAD("true or false");
    if (IS("camera", "invert_wheel_zoom"))
        return parse_bool(v, &s->invert_wheel_zoom) || BAD("true or false");
    if (IS("controller", "camera_mode"))
        return (lookup(PAD_NAMES, v, &i) && (s->pad_camera_mode = (uint32_t)i, 1)) || BAD("a controller button");
    if (IS("controller", "reset_camera"))
        return (lookup(PAD_NAMES, v, &i) && (s->pad_reset_camera = (uint32_t)i, 1)) || BAD("a controller button");
    if (IS("controller", "camera_stick")) {
        if (!lstrcmpiA(v, "right") || !lstrcmpiA(v, "left"))
            return s->pad_left_stick = !lstrcmpiA(v, "left"), 1;
        return BAD("right or left");
    }
    if (IS("keyboard", "camera_mode"))
        return key_code(v, &s->key_camera_mode) || BAD("a key name");
    if (IS("keyboard", "quarter_turn_left"))
        return key_code(v, &s->key_turn_left) || BAD("a key name");
    if (IS("keyboard", "quarter_turn_right"))
        return key_code(v, &s->key_turn_right) || BAD("a key name");
    if (IS("keyboard", "reset_camera"))
        return key_code(v, &s->key_reset_camera) || BAD("a key name");
    return 0;
#undef IS
#undef BAD
}

static int path_of(wchar_t *out)
{
    return mod_file_path(L"tor-free-camera.ini", out, MAX_PATH);
}

static FILETIME stamp(const wchar_t *path)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    FILETIME none = {0, 0};
    return GetFileAttributesExW(path, GetFileExInfoStandard, &a) ? a.ftLastWriteTime : none;
}

static FILETIME seen;

static void read_file(const wchar_t *path)
{
    settings s = DEFAULTS;
    problems = 0;
    char buf[16384];
    DWORD got = 0;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        log_line("settings: can't read tor-free-camera.ini (error %lu); using the defaults", GetLastError());
    } else {
        ReadFile(h, buf, sizeof buf - 1, &got, NULL);
        CloseHandle(h);
    }
    buf[got] = 0;
    if (got >= 3 && (uint8_t)buf[0] == 0xEF && (uint8_t)buf[1] == 0xBB && (uint8_t)buf[2] == 0xBF)
        memset(buf, ' ', 3); /* UTF-8 byte order mark from Notepad */

    char section[32] = "";
    int line = 0;
    for (char *next = buf; next && *next;) {
        char *l = next;
        next = strchr(l, '\n');
        if (next)
            *next++ = 0;
        line++;
        char *c = strpbrk(l, ";#");
        if (c)
            *c = 0;
        l = trim(l);
        if (!*l)
            continue;
        if (*l == '[') {
            char *e = strchr(l, ']');
            if (!e) {
                problem(line, "\"%s\" has no closing ]%s", l, "");
                continue;
            }
            *e = 0;
            lstrcpynA(section, trim(l + 1), sizeof section);
            continue;
        }
        char *eq = strchr(l, '=');
        if (!eq) {
            problem(line, "\"%s\" isn't name = value%s", l, "");
            continue;
        }
        *eq = 0;
        char *name = trim(l), *value = trim(eq + 1);
        if (!apply(&s, section, name, value, line))
            problem(line, "unknown setting \"%s\" in [%s]; ignored", name, section);
    }

    int keys[4] = {s.key_camera_mode, s.key_turn_left, s.key_turn_right, s.key_reset_camera};
    for (int i = 0; i < 4; i++)
        for (int j = i + 1; j < 4; j++)
            if (keys[i] && keys[i] == keys[j]) {
                log_line("settings: two keyboard actions share one key; keeping the default keys");
                s.key_camera_mode = DEFAULTS.key_camera_mode, s.key_turn_left = DEFAULTS.key_turn_left;
                s.key_turn_right = DEFAULTS.key_turn_right, s.key_reset_camera = DEFAULTS.key_reset_camera;
                problems++;
                i = j = 4;
            }
    if (s.pad_camera_mode == s.pad_reset_camera) {
        log_line("settings: the controller's camera_mode and reset_camera are the same button; keeping the defaults");
        s.pad_camera_mode = DEFAULTS.pad_camera_mode, s.pad_reset_camera = DEFAULTS.pad_reset_camera;
        problems++;
    }

    current = s;
    loaded = 1;
    log_line("settings: read tor-free-camera.ini (%d problem%s): stick %.0f deg/s, mouse %.2f deg/px, flick %d, "
             "tilt stick %.0f deg/s, mouse %.2f deg/px; invert stick turn %d, mouse turn %d, stick tilt %d, mouse "
             "tilt %d, d-pad zoom %d, wheel zoom %d; pad camera mode %#x, reset %#x, %s stick; keys camera mode %#x, "
             "quarter turns %#x/%#x, reset %#x",
             problems, problems == 1 ? "" : "s", (double)s.stick_turn_speed, (double)s.mouse_turn_speed,
             s.flick_quarter_turn, (double)s.stick_tilt_speed, (double)s.mouse_tilt_speed, s.invert_stick_turn,
             s.invert_mouse_turn, s.invert_stick_tilt, s.invert_mouse_tilt, s.invert_dpad_zoom, s.invert_wheel_zoom,
             s.pad_camera_mode, s.pad_reset_camera, s.pad_left_stick ? "left" : "right", s.key_camera_mode,
             s.key_turn_left, s.key_turn_right, s.key_reset_camera);
}

void settings_load(void)
{
    wchar_t path[MAX_PATH];
    if (!path_of(path)) {
        log_line("settings: no path for tor-free-camera.ini; using the defaults");
        current = DEFAULTS;
        loaded = 1;
        return;
    }
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
        HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD written = 0;
        if (h != INVALID_HANDLE_VALUE) {
            WriteFile(h, DEFAULT_FILE, sizeof DEFAULT_FILE - 1, &written, NULL);
            CloseHandle(h);
            log_line("settings: tor-free-camera.ini was missing; wrote the defaults");
        } else {
            log_line("settings: tor-free-camera.ini is missing and can't be written (error %lu)", GetLastError());
        }
    }
    seen = stamp(path);
    read_file(path);
}

void settings_poll(void)
{
    static DWORD last;
    DWORD now = GetTickCount();
    if (now - last < 1000)
        return;
    last = now;
    wchar_t path[MAX_PATH];
    if (!path_of(path))
        return;
    FILETIME t = stamp(path);
    if (CompareFileTime(&t, &seen) == 0)
        return;
    seen = t;
    if (t.dwLowDateTime == 0 && t.dwHighDateTime == 0) {
        log_line("settings: tor-free-camera.ini is gone; keeping the settings in effect");
        return;
    }
    read_file(path);
}
