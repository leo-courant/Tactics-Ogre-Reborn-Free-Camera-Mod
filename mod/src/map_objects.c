/* Map objects turn with the camera like the units (ticket 18, ADR 0004).
 *
 * Bushes, rocks, braziers, crates and the like are not part of the map mesh.
 * Each is a sprite object (vtable 0x688ce0 in the analysis copy) in the
 * battle's draw-list manager, next to the units, and its sprite data has the
 * four facings a unit's has: one picture, and per animation the direction
 * table reads 0 = the picture, 1 = mirrored, 2 = the picture, 3 = mirrored.
 * facing.c permutes those tables like every other, so at 90 and 270 degrees
 * a map object facing 0 should show its picture mirrored, which is also the
 * side the map's light then comes from (docs/camera-code.md, "Map objects").
 *
 * But a sprite reads its table only when its animation is set and at each new
 * keyframe. The braziers' flame animates, so they pick up the turned entry by
 * themselves; bushes, rocks and stands have a single keyframe that never ends,
 * so they keep the entry they were given at the start of the Battle. So
 * whenever facing.c has rewritten a table, we set each map object's animation
 * again, through the sprite's own set-direction (0x2e0cd0: SetAnimation with
 * the animation and direction it already has), and each shows its turned
 * entry from that frame on. Only map objects: a unit picks the entry up at
 * its next keyframe, and setting its animation again would cut it short.
 *
 * The hook is on the draw-list queue (0x3a2610, rcx = the manager), which the
 * game calls each frame to queue the units and map objects for drawing. It
 * runs on the game's thread, as View build does, where facing.c writes, so a
 * table is never half written when a map object reads it. Nothing
 * of the game's is written: setting a sprite's animation is what the game
 * itself does when a direction changes.
 */

#include <windows.h>

#include "facing.h"
#include "hook.h"
#include "log.h"
#include "map_objects.h"
#include "parts.h"

/* The draw-list queue 0x3a2610: its first 5 bytes (mov [rsp+10], rbx) move
 * to the gateway. Unique in .text. */
static const char QUEUE_PATTERN[] =
    "48 89 5C 24 10 48 89 6C 24 18 56 41 54 41 55 41 56 41 57 48 83 EC 70 48 8B F1";
#define QUEUE_STOLEN 5

/* The map object constructor 0x35dd70: its lea rax, [vtable] at +0x0e.
 * Unique in .text. */
static const char CTOR_PATTERN[] =
    "40 53 48 83 EC 20 48 8B D9 E8 ?? ?? ?? ?? 48 8D 05 ?? ?? ?? ?? 48 89 03 33 C0 48 89 83 20 01 00 00 "
    "48 89 83 28 01 00 00 88 83 38 01 00 00 48 8B C3 C7 83 30 01 00 00 CD CC 4C 3E";
#define CTOR_VTABLE_LEA 0x0e

/* The sprite's set-direction 0x2e0cd0 (mov r8d, edx; mov r9b, 1; movzx edx,
 * [rcx+9]; jmp SetAnimation), with the start of the next function to make it
 * unique in .text. */
static const char SET_DIRECTION_PATTERN[] =
    "44 8B C2 41 B1 01 0F B6 51 09 E9 ?? ?? ?? ?? CC 4C 8B DC 57 41 55 48 81 EC 28 01 00 00";

/* The draw-list manager: an array of object pointers, then their count. */
#define MANAGER_COUNT 0x7c0
#define MANAGER_MAX (MANAGER_COUNT / 8)
/* An object in it: its vtable at +0, active at +0x10, sprite at +0x40. */
#define OBJECT_ACTIVE 0x10
#define OBJECT_SPRITE 0x40
/* A sprite: its bank slot pointer at +0, the direction it shows at +0x0c. */
#define SPRITE_DIRECTION 0x0c

typedef void (*queue_fn)(uint8_t *manager, void *a, void *b);
typedef void (*set_direction_fn)(uint8_t *sprite, unsigned direction);
static queue_fn queue;
static set_direction_fn set_direction;
static const uint8_t *map_object_vtable;
static unsigned writes_seen;

static int reapply(uint8_t *manager)
{
    unsigned n = *(const unsigned *)(manager + MANAGER_COUNT);
    int count = 0;
    for (unsigned i = 0; i < n && i < MANAGER_MAX; i++) {
        uint8_t *o = ((uint8_t **)manager)[i];
        if (!o || *(const uint8_t **)o != map_object_vtable || !o[OBJECT_ACTIVE])
            continue;
        uint8_t *sprite = o + OBJECT_SPRITE;
        if (!*(void **)sprite)
            continue;
        set_direction(sprite, sprite[SPRITE_DIRECTION]);
        count++;
    }
    return count;
}

static void queue_hook(uint8_t *manager, void *a, void *b)
{
    unsigned writes = facing_table_writes();
    if (writes != writes_seen) {
        writes_seen = writes;
        int count = reapply(manager);
        if (count)
            log_line("map objects: %d made to look their facing up again", count);
    }
    queue(manager, a, b);
}

void map_objects_install(uint8_t *exe_base, code_range text)
{
    uint8_t *q, *ctor, *setdir;
    int a = scan(text, QUEUE_PATTERN, &q), b = scan(text, CTOR_PATTERN, &ctor),
        c = scan(text, SET_DIRECTION_PATTERN, &setdir);
    if (a != 1 || b != 1 || c != 1) {
        log_line("map objects: queue, constructor and set-direction patterns: %d, %d and %d matches; "
                 "map objects as stock", a, b, c);
        part_off("map objects");
        return;
    }
    map_object_vtable = hook_rip_target(ctor + CTOR_VTABLE_LEA, 3, 7);
    set_direction = (set_direction_fn)setdir;
    writes_seen = facing_table_writes();
    const char *why = NULL;
    void *gateway = hook_entry(q, QUEUE_STOLEN, (const void *)queue_hook, &why);
    if (!gateway) {
        log_line("map objects: draw-list queue: %s; map objects as stock", why);
        return;
    }
    queue = (queue_fn)gateway;
    log_line("map objects: draw-list queue at RVA %#llx (analysis copy: 0x3a2610) hooked; vtable RVA %#llx "
             "(0x688ce0), set-direction RVA %#llx (0x2e0cd0)",
             (unsigned long long)(q - exe_base), (unsigned long long)(map_object_vtable - exe_base),
             (unsigned long long)(setdir - exe_base));
}
