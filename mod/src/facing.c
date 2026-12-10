/* Unit facing follows the Yaw Offset (ADR 0004, ticket 06).
 *
 * A unit's direction is stored in world terms (unit +0x30: 0 = +x, 1 = +z,
 * 2 = -x, 3 = -z), and its sprite shows that direction as drawn for the
 * Default View. The sprite looks its animation up in shared sprite data
 * ("SAS3" files, one per slot of a bank of 25): entry anim*4 + direction of a
 * table at +0x10 gives the keyframe sequence (offset >> 1) and, in bit 0,
 * whether to mirror it. No camera state goes into that choice
 * (docs/camera-code.md, "Unit facing").
 *
 * Turning the camera by q quarter turns means a unit facing direction d must
 * look as direction (d + q) & 3 looked in the Default View. Rather than
 * patch the twenty-odd places that read a sprite's direction, we permute each
 * loaded table: entry [a*4 + k] gets the original [a*4 + ((k + q) & 3)].
 * At q = 0 the original table is written back exactly. A sprite picks up the
 * new entry at its next keyframe (a quarter of a second at most when idle).
 *
 * The bank's address comes from the function that sets a unit's sprite bank
 * (RVA 0x3423b0, lea at +0x10), its size from the bank loader (RVA 0x2d9ca0,
 * cmp rax, 0x19 at +0x13).
 *
 * Some animations have pictures only for directions 0 and 1 (the front; 2
 * and 3 are 0, no picture): on every unit slot, numbers 113 to 116 and, on
 * most, 17. The turn order bar's unit icons use one. Permuted, a quarter
 * turn gave the icons "no picture", and since an icon holds one keyframe it
 * stayed empty until the bar was rebuilt at 0 degrees (ticket 96). Those
 * animations are left as the game loaded them: there is no other side to
 * turn to.
 *
 * One slot is left as the game loaded it: the cursor hand's (ticket 45). The
 * blue hand that points down at the cursor's cell is a sprite the game keeps
 * in its own data (RVA 0xd6ad40, next to the view controller), always shown
 * with direction 0, and its table reads "the picture, mirrored, the picture,
 * mirrored" like a map object's. Permuted, it showed mirrored at 90 and 270
 * degrees. It is a pointer, not a thing on the map, so it has no facing to
 * turn: its slot (read from the sprite each update, since a Battle may load
 * it elsewhere) keeps its original table.
 */

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "facing.h"
#include "hook.h"
#include "log.h"

static const char BANK_USER_PATTERN[] =
    "48 89 5C 24 08 57 48 83 EC 20 48 8B F9 48 63 C2 48 8D 0D ?? ?? ?? ?? 45 33 C0 33 D2 48 8D 04 C1 "
    "66 C7 87 A4 00 00 00 00 00";
#define BANK_USER_LEA 0x10
static const char BANK_LOADER_PATTERN[] =
    "45 33 C0 4C 8B D1 44 39 42 04 7E 27 41 8B C0 4C 8D 4A 08 48 83 F8 19 7D 1A 41 8B 09 41 FF C0 "
    "48 03 CA 49 83 C1 04 49 89 0C C2";
#define BANK_LOADER_COUNT 0x16 /* imm8 of cmp rax, 0x19 */
/* In the cursor move (at RVA 0x35f8c9): mov rax,[rbx+0x48]; lea rdx,[rsp+0x40];
 * lea rcx,[cursor hand] at +0x09; then the hand's draw. Unique in .text. */
static const char HAND_USER_PATTERN[] =
    "48 8B 43 48 48 8D 54 24 40 48 8D 0D ?? ?? ?? ?? 44 0F B6 40 30 E8 ?? ?? ?? ?? E9 ?? ?? ?? ?? "
    "F6 83 C8 1C 00 00 02";
#define HAND_USER_LEA 0x09

#define MAX_SLOTS 64
#define MAX_ENTRIES 100000

static uint8_t *const *bank;
static int bank_slots;
/* The cursor hand's sprite; its +0x00 points at the bank entry of its slot. */
static uint8_t *const *hand;
static int hand_slot = -1; /* last logged */

/* Per slot: the data we permuted, its original table, and what we wrote. */
typedef struct {
    uint8_t *data;
    uint32_t n;
    uint32_t *orig;
    int q; /* quarter turns currently written; 0 = original */
} slot_state;
static slot_state slots[MAX_SLOTS];
static int applied_q;
static unsigned table_writes; /* tables rewritten so far, for map_objects.c */

static uint32_t *table_of(uint8_t *data, uint32_t *n)
{
    if (!data || memcmp(data, "SAS3", 4) != 0)
        return NULL;
    uint32_t count;
    memcpy(&count, data + 0xc, 4);
    if (count == 0 || count % 4 || count > MAX_ENTRIES)
        return NULL;
    *n = count;
    return (uint32_t *)(data + 0x10);
}

/* The entry direction k of the animation at index a gets at q quarter turns.
 * An animation missing a direction (entry 0) keeps all four as loaded. */
static uint32_t turned_entry(const uint32_t *orig, uint32_t a, int k, int q)
{
    if (!orig[a] || !orig[a + 1] || !orig[a + 2] || !orig[a + 3])
        return orig[a + k];
    return orig[a + ((k + q) & 3)];
}

static void permute(uint32_t *dst, const uint32_t *orig, uint32_t n, int q)
{
    for (uint32_t a = 0; a < n; a += 4)
        for (int k = 0; k < 4; k++)
            dst[a + k] = turned_entry(orig, a, k, q);
}

/* Does the live table hold exactly what we wrote last? If not, the game has
 * replaced the data, and our saved original is stale. */
static int still_ours(const slot_state *s, const uint32_t *tbl)
{
    for (uint32_t a = 0; a < s->n; a += 4)
        for (int k = 0; k < 4; k++)
            if (tbl[a + k] != turned_entry(s->orig, a, k, s->q))
                return 0;
    return 1;
}

static void forget(slot_state *s)
{
    free(s->orig);
    memset(s, 0, sizeof *s);
}

static void update_slot(slot_state *s, uint8_t *data, int q)
{
    uint32_t n = 0;
    uint32_t *tbl = table_of(data, &n);
    if (s->data && (s->data != data || !tbl || s->n != n || !still_ours(s, tbl)))
        forget(s); /* reloaded or gone: the game's data is original again */
    if (!tbl)
        return;
    if (!s->data) {
        if (q == 0)
            return;
        s->orig = malloc(n * sizeof *s->orig);
        if (!s->orig)
            return;
        memcpy(s->orig, tbl, n * sizeof *s->orig);
        s->data = data, s->n = n, s->q = 0;
    }
    if (s->q != q) {
        permute(tbl, s->orig, n, q);
        s->q = q;
        table_writes++;
    }
    if (q == 0)
        forget(s);
}

/* Quarter turns for a Yaw Offset, keeping the current one until the offset is
 * 5 degrees past the halfway point, so 45 degrees doesn't flicker. */
static int quarter_for(float degrees)
{
    float centre = (float)applied_q * 90.0f, d = degrees - centre;
    while (d > 180.0f)
        d -= 360.0f;
    while (d < -180.0f)
        d += 360.0f;
    if (d >= -50.0f && d <= 50.0f)
        return applied_q;
    return (int)((degrees + 45.0f) / 90.0f) & 3;
}

/* The bank slot the cursor hand uses now, or -1. */
static int hand_slot_now(void)
{
    if (!hand)
        return -1;
    const uint8_t *entry = (const uint8_t *)*hand, *first = (const uint8_t *)bank;
    if (entry < first || entry >= first + bank_slots * sizeof *bank || (entry - first) % sizeof *bank)
        return -1;
    return (int)((entry - first) / sizeof *bank);
}

void facing_update(float yaw_degrees)
{
    if (!bank)
        return;
    int q = yaw_degrees == 0.0f ? 0 : quarter_for(yaw_degrees);
    if (q != applied_q)
        log_line("facing: units shown turned by %d quarter turns", q);
    applied_q = q;
    int keep = hand_slot_now();
    if (keep != hand_slot && keep >= 0)
        log_line("facing: cursor hand in slot %d, left as the game drew it", keep);
    hand_slot = keep;
    for (int i = 0; i < bank_slots; i++)
        update_slot(&slots[i], bank[i], i == keep ? 0 : q);
}

unsigned facing_table_writes(void)
{
    return table_writes;
}

int facing_hand_found(void)
{
    return hand != NULL;
}

int facing_install(uint8_t *exe_base, code_range text)
{
    uint8_t *user, *loader;
    int n = scan(text, BANK_USER_PATTERN, &user);
    int m = scan(text, BANK_LOADER_PATTERN, &loader);
    if (n != 1 || m != 1) {
        log_line("facing: sprite bank patterns: %d and %d matches; unit facing stays stock", n, m);
        return 0;
    }
    int count = loader[BANK_LOADER_COUNT];
    if (count <= 0 || count > MAX_SLOTS) {
        log_line("facing: sprite bank of %d slots; unit facing stays stock", count);
        return 0;
    }
    bank = (uint8_t *const *)hook_rip_target(user + BANK_USER_LEA, 3, 7);
    bank_slots = count;
    log_line("facing: sprite bank at RVA %#llx (analysis copy: 0xd69dd0), %d slots",
             (unsigned long long)((const uint8_t *)bank - exe_base), count);
    uint8_t *hand_user;
    if (scan(text, HAND_USER_PATTERN, &hand_user) == 1) {
        hand = (uint8_t *const *)hook_rip_target(hand_user + HAND_USER_LEA, 3, 7);
        log_line("facing: cursor hand sprite at RVA %#llx (analysis copy: 0xd6ad40)",
                 (unsigned long long)((const uint8_t *)hand - exe_base));
    } else {
        log_line("facing: cursor hand pattern not found once; the hand turns with the units");
    }
    return 1;
}
