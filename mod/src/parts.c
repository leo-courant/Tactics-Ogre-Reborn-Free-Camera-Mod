/* The mod's parts, needed or extra (parts.h, ADR 0009, ticket 84). */

#include <stdio.h>

#include "log.h"
#include "parts.h"

/* The one table of the split. A part is needed when a turned view without it
 * looks broken; `without` says what a player would see (docs/mod.md lists the
 * same). */
static const struct {
    const char *name; /* as the part's own log lines begin */
    int needed;
    const char *without;
} table[PART_COUNT] = {
    [PART_YAW] = {"yaw", 1, "no turned view at all"},
    [PART_HIDDEN_SIDES] = {"hidden sides", 1, "open backs of walls and cliffs"},
    [PART_FACING] = {"facing", 1, "units face the wrong way"},
    [PART_PLACEMENT] = {"placement", 1, "units stand off their cells"},
    [PART_CURSOR] = {"cursor", 1, "the cursor moves the wrong way on screen"},
    [PART_KEEP_VIEW] = {"keep view", 1, "the pan, the cursor following and the view steps run the camera off the map"},
    [PART_KBM] = {"kbm", 1, "no keyboard and mouse Camera Mode"},
    [PART_CAMERA_MODE] = {"camera mode", 1, "no controller Camera Mode"},
    [PART_FIGURES] = {"fade", 0, "no Figures (walls and houses still fade)"},
    [PART_CURSOR_HAND] = {"facing: cursor hand", 0, "the cursor hand mirrored at 90 and 270 degrees"},
    [PART_MAP_OBJECTS] = {"map objects", 0, "Map Objects keep their Default View facing"},
    [PART_GROUND] = {"ground", 0, "turns about the middle of the screen, not the cursor"},
    [PART_GLOW] = {"glow", 0, "effects show through walls"},
};

static signed char state[PART_COUNT]; /* 0 not tried, 1 started, -1 off */

void part_started(part p, int ok)
{
    if (p >= 0 && p < PART_COUNT)
        state[p] = ok ? 1 : -1;
}

int parts_turning(void)
{
    for (int p = 0; p < PART_COUNT; p++)
        if (table[p].needed && state[p] != 1)
            return 0;
    return 1;
}

int parts_off(void)
{
    int n = 0;
    for (int p = 0; p < PART_COUNT; p++)
        n += state[p] < 0;
    return n;
}

/* The names of the parts off (needed only, or all), "a, b and c". */
static void names_off(int needed_only, char *out, size_t size)
{
    int total = 0, done = 0;
    for (int p = 0; p < PART_COUNT; p++)
        total += state[p] < 0 && (!needed_only || table[p].needed);
    out[0] = 0;
    size_t used = 0;
    for (int p = 0; p < PART_COUNT && used < size; p++) {
        if (state[p] >= 0 || (needed_only && !table[p].needed))
            continue;
        done++;
        int n = snprintf(out + used, size - used, "%s%s", done == 1 ? "" : done == total ? " and " : ", ",
                         table[p].name);
        used += n > 0 ? (size_t)n : 0;
    }
}

void parts_log_turning(void)
{
    if (parts_turning())
        return;
    char names[512];
    names_off(1, names, sizeof names);
    log_line("camera mode: off for this session: %s could not start (a game update may have moved the code they "
             "look for); the view is never turned, the game plays as stock, and the extras are left out",
             names[0] ? names : "a needed part");
    for (int p = 0; p < PART_COUNT; p++)
        if (table[p].needed && state[p] < 0)
            log_line("parts: without %s: %s", table[p].name, table[p].without);
}

void parts_log_summary(void)
{
    int off = parts_off();
    if (!off) {
        log_line("parts: all %d started", PART_COUNT);
        return;
    }
    char names[512];
    names_off(0, names, sizeof names);
    log_line("parts: %d off: %s%s", off, names, parts_turning() ? "; Camera Mode on without them" : "");
}
