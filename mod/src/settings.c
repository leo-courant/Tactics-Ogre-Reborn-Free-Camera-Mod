/* The settings file, tor-free-camera.ini (ticket 10). See settings.h.
 *
 * A plain .ini: [sections], name = value, and comments after ; or #. Names
 * and values are not case-sensitive. Each entry is checked on its own: a bad
 * one keeps its default and is logged, the rest still apply. settle_degrees,
 * gone in ticket 38 and not back with the Free Turn in ticket 64, is skipped
 * without a word: a player's older file may still have it. So is
 * invert_stick_zoom, read as invert_dpad_zoom since the zoom moved to the
 * D-pad (ticket 65).
 *
 * The file is the player's: the release zip doesn't ship it and the mod never
 * rewrites it (ADR 0011). It's written with the defaults when missing. On
 * start, an existing file that lacks entries this version knows gains them, with
 * their comments, at its end under "; added by <version>" (ticket 85): see
 * add_missing. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <xinput.h>

#include "log.h"
#include "settings.h"

#ifndef MOD_VERSION
#define MOD_VERSION "dev" /* mod/build.sh passes mod/VERSION */
#endif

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

/* The default file: mod/tor-free-camera.ini, written when the player has none
 * (the release zip doesn't ship it: ADR 0011). Its entries and their comments
 * are also what add_missing appends. */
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

enum { LINE_BLANK, LINE_SECTION, LINE_ENTRY, LINE_NO_BRACKET, LINE_NO_EQUALS };

/* Splits one line in place, its comment cut off: a section's name, or an
 * entry's name and value, trimmed. *a is the trimmed line for the bad kinds. */
static int split_line(char *l, char **a, char **b)
{
    char *c = strpbrk(l, ";#");
    if (c)
        *c = 0;
    *a = l = trim(l);
    if (!*l)
        return LINE_BLANK;
    if (*l == '[') {
        char *e = strchr(l, ']');
        if (!e)
            return LINE_NO_BRACKET;
        *e = 0;
        *a = trim(l + 1);
        return LINE_SECTION;
    }
    char *eq = strchr(l, '=');
    if (!eq)
        return LINE_NO_EQUALS;
    *eq = 0;
    *a = trim(l);
    *b = trim(eq + 1);
    return LINE_ENTRY;
}

/* Cuts the line at *next off (nul in place of its \n) and moves *next on. */
static char *take_line(char **next)
{
    char *l = *next, *nl = strchr(l, '\n');
    if (nl)
        *nl++ = 0;
    *next = nl ? nl : l + strlen(l);
    return l;
}

static int problems;

static void problem(int line, const char *fmt, const char *a, const char *b)
{
    char msg[256];
    snprintf(msg, sizeof msg, fmt, a, b);
    log_line("settings: line %d: %s", line, msg);
    problems++;
}

/* An old name that is still read stands for its new one. */
static const char *current_name(const char *section, const char *name)
{
    if (!lstrcmpiA(section, "camera") && !lstrcmpiA(name, "invert_stick_zoom"))
        return "invert_dpad_zoom"; /* its name until ticket 65 */
    return name;
}

/* Applies one name = value; returns 0 if the name is unknown. */
static int apply(settings *s, const char *section, const char *name, const char *v, int line)
{
    const char *now = current_name(section, name);
#define IS(sec, n) (!lstrcmpiA(section, sec) && !lstrcmpiA(now, n))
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
    if (IS("camera", "invert_dpad_zoom"))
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
    for (char *next = buf; *next;) {
        char *a, *b;
        line++;
        switch (split_line(take_line(&next), &a, &b)) {
        case LINE_SECTION:
            lstrcpynA(section, a, sizeof section);
            break;
        case LINE_NO_BRACKET:
            problem(line, "\"%s\" has no closing ]%s", a, "");
            break;
        case LINE_NO_EQUALS:
            problem(line, "\"%s\" isn't name = value%s", a, "");
            break;
        case LINE_ENTRY:
            if (!apply(&s, section, a, b, line))
                problem(line, "unknown setting \"%s\" in [%s]; ignored", a, section);
            break;
        }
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

/* One entry of the default file, as offsets into DEFAULT_FILE. A group is a
 * run of comment lines and the entries right under them; add_missing writes a
 * group's comments once, above the first of its entries it appends. */
typedef struct {
    char section[32], name[40];
    int group, group_end; /* the group's comment lines (empty if it has none) */
    int start, end;       /* the entry's own line, its line ending included */
} default_entry;

#define MAX_DEFAULTS 48

static int default_entries(default_entry *out)
{
    static char copy[sizeof DEFAULT_FILE];
    memcpy(copy, DEFAULT_FILE, sizeof DEFAULT_FILE);
    char section[32] = "";
    int n = 0, group = -1, group_end = -1, in_entries = 0;
    for (char *next = copy; *next;) {
        int start = (int)(next - copy);
        char *l = take_line(&next), *a, *b, *t = l;
        while (*t == ' ' || *t == '\t')
            t++;
        if (*t == ';' || *t == '#') {
            if (group < 0 || in_entries)
                group = start, in_entries = 0;
            continue;
        }
        switch (split_line(l, &a, &b)) {
        case LINE_ENTRY:
            if (!in_entries) {
                if (group < 0)
                    group = start;
                group_end = start, in_entries = 1;
            }
            if (n < MAX_DEFAULTS) {
                default_entry *e = &out[n++];
                lstrcpynA(e->section, section, sizeof e->section);
                lstrcpynA(e->name, a, sizeof e->name);
                e->group = group, e->group_end = group_end;
                e->start = start, e->end = (int)(next - copy);
            }
            break;
        case LINE_SECTION:
            lstrcpynA(section, a, sizeof section);
            /* fall through */
        default:
            group = -1, in_entries = 0;
        }
    }
    return n;
}

/* Appends DEFAULT_FILE[from, to) to out, each line ending as eol. */
static size_t put_lines(char *out, size_t len, int from, int to, const char *eol)
{
    for (int i = from; i < to; i++)
        if (DEFAULT_FILE[i] == '\n') {
            memcpy(out + len, eol, strlen(eol));
            len += strlen(eol);
        } else if (DEFAULT_FILE[i] != '\r') {
            out[len++] = DEFAULT_FILE[i];
        }
    return len;
}

static size_t put(char *out, size_t len, const char *s)
{
    memcpy(out + len, s, strlen(s));
    return len + strlen(s);
}

/* Ticket 85 (ADR 0011): an existing file that lacks entries this version knows
 * gains them at its end, after a blank line and "; added by <version>", each
 * with the comments above it in the default file and under its section's
 * header (written again unless the file already ends in that section; the
 * reader takes a section that appears twice). The player's bytes stay as they
 * are, in front; the new lines take the file's line endings. An entry counts as
 * present under its old name too (invert_stick_zoom); settle_degrees is in no
 * default, so it's never added. The new file is written beside the old one and
 * renamed over it, so a crash leaves one or the other, never half a file. A
 * complete file is left alone: not even opened for writing. Runs once, on
 * start, before the stamp the reload watcher compares against is taken. */
static void add_missing(const wchar_t *path)
{
    static char old[16384], scan[sizeof old], out[sizeof old + sizeof DEFAULT_FILE + 128];
    DWORD got = 0;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return; /* read_file says why */
    DWORD size = GetFileSize(h, NULL);
    int whole = size < sizeof old && ReadFile(h, old, size, &got, NULL) && got == size;
    CloseHandle(h);
    if (!whole) {
        log_line("settings: couldn't read all of tor-free-camera.ini; no new entries added to it");
        return;
    }
    old[got] = 0;
    memcpy(scan, old, got + 1);
    if (got >= 3 && (uint8_t)scan[0] == 0xEF && (uint8_t)scan[1] == 0xBB && (uint8_t)scan[2] == 0xBF)
        memset(scan, ' ', 3);

    static default_entry e[MAX_DEFAULTS];
    int n = default_entries(e);
    char present[MAX_DEFAULTS] = {0}, section[32] = "";
    for (char *next = scan; *next;) {
        char *a, *b;
        int kind = split_line(take_line(&next), &a, &b);
        if (kind == LINE_SECTION)
            lstrcpynA(section, a, sizeof section);
        if (kind == LINE_ENTRY)
            for (int i = 0; i < n; i++)
                if (!lstrcmpiA(e[i].section, section) && !lstrcmpiA(e[i].name, current_name(section, a)))
                    present[i] = 1;
    }
    int missing = 0;
    for (int i = 0; i < n; i++)
        missing += !present[i];
    if (!missing)
        return;

    const char *eol = memchr(old, '\n', got) && !strstr(old, "\r\n") ? "\n" : "\r\n";
    char names[512] = "";
    size_t len = got;
    memcpy(out, old, got);
    if (got && old[got - 1] != '\n')
        len = put(out, len, eol);
    if (got)
        len = put(out, len, eol);
    len = put(out, len, "; added by " MOD_VERSION);
    len = put(out, len, eol);
    const char *in = section; /* the section the file ends in */
    int group = -1, added = 0;
    for (int i = 0; i < n; i++) {
        if (present[i])
            continue;
        if (lstrcmpiA(e[i].section, in)) {
            if (added)
                len = put(out, len, eol);
            len = put(out, len, "[");
            len = put(out, len, e[i].section);
            len = put(out, len, "]");
            len = put(out, len, eol);
            in = e[i].section, group = -1;
        }
        if (e[i].group != group)
            len = put_lines(out, len, e[i].group, e[i].group_end, eol);
        group = e[i].group;
        len = put_lines(out, len, e[i].start, e[i].end, eol);
        if (DEFAULT_FILE[e[i].end - 1] != '\n')
            len = put(out, len, eol);
        snprintf(names + strlen(names), sizeof names - strlen(names), "%s%s", added++ ? ", " : "", e[i].name);
    }

    wchar_t tmp[MAX_PATH];
    if (!mod_file_path(L"tor-free-camera.ini.new", tmp, MAX_PATH))
        return;
    h = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    int ok = h != INVALID_HANDLE_VALUE && WriteFile(h, out, (DWORD)len, &written, NULL) && written == len &&
             FlushFileBuffers(h);
    DWORD err = GetLastError();
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    if (ok && !MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        ok = 0, err = GetLastError();
    if (ok) {
        log_line("settings: tor-free-camera.ini lacked %d entr%s this version knows; added at its end: %s", added,
                 added == 1 ? "y" : "ies", names);
    } else {
        log_line("settings: couldn't add the %d new entr%s to tor-free-camera.ini (error %lu); it's left as it "
                 "was, and they keep their defaults",
                 added, added == 1 ? "y" : "ies", err);
        DeleteFileW(tmp);
    }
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
    } else {
        add_missing(path);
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
