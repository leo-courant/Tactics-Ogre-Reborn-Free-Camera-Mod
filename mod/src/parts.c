/* The mod's parts that are off (ticket 83). See parts.h. All the installs run
 * on one thread, before the game's first frame, so no lock is needed. */

#include <string.h>

#include "parts.h"

#define MAX_PARTS 32
static const char *off[MAX_PARTS];
static int count;
static char names[512];

void part_off(const char *name)
{
    for (int i = 0; i < count; i++)
        if (!strcmp(off[i], name))
            return;
    if (count == MAX_PARTS)
        return;
    off[count++] = name;
    size_t len = strlen(names);
    if (len + strlen(name) + 3 < sizeof names) {
        if (len)
            strcat(names, ", ");
        strcat(names, name);
    }
}

int parts_off(void)
{
    return count;
}

const char *parts_off_names(void)
{
    return names;
}
