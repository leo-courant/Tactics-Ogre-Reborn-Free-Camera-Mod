/* Units stand on their cells at any Yaw Offset (ticket 15).
 *
 * Each frame the game queues its units for drawing (RVA 0x35fcc0 in the
 * analysis copy, through 0x3a2610) and hands every unit one shared world
 * offset, added to where its sprite is drawn. The game works it out from two
 * halves that cancel in the stock views:
 *
 *   - an angle: the turned view's "screen down" direction, laid flat on the
 *     ground, against a fixed reference direction (1, 0, -1). Its quadrant
 *     picks a corner of a cell from a table, (+-0.5, 0, +-0.5), blended
 *     towards the next corner by the angle's remainder;
 *   - a correction from the game's own camera object (where a ray from its up
 *     vector along its view meets the ground).
 *
 * The mod turns only the view (ADR 0002), so the angle sees the turned view
 * while the correction sees the unturned camera. They stop cancelling, and
 * the offset grows to a whole cell at 90 and 270 degrees: units are drawn
 * beside their cell, away from their shadow and cursor box.
 *
 * Turning the reference direction by the same Yaw Offset gives the angle the
 * game would measure in the stock view, so the offset is the stock one again.
 * The reference is loaded by one instruction, movaps xmm0, [rip+disp32]; we
 * point it at our own copy, which holds the game's exact bytes whenever the
 * view isn't turned. The game's data is never written.
 */

#include <math.h>
#include <string.h>
#include <windows.h>

#include "hook.h"
#include "log.h"
#include "parts.h"
#include "placement.h"

/* Unit sprite offset (RVA 0x35fcc0): movaps xmm0, [reference] at +0x1f. */
static const char SPRITE_OFFSET_PATTERN[] =
    "48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 55 41 56 41 57 48 8D 68 A1 48 81 EC F0 00 00 00 "
    "0F 28 05 ?? ?? ?? ?? 4C 8B F2 0F 29 70 D8 48 8B F1";
#define REFERENCE_LOAD 0x1f /* 0F 28 05 disp32 */

static float stock_ref[4];     /* the game's reference direction, as found */
static float *ref;             /* our copy, 16-byte aligned, near the exe */
static float applied = 0.0f;   /* degrees ref is turned by now */

void placement_view_turned(float degrees)
{
    if (!ref || degrees == applied)
        return;
    applied = degrees;
    if (degrees == 0.0f) {
        memcpy(ref, stock_ref, sizeof stock_ref);
        return;
    }
    /* The same turn yaw.c gives the camera (turn_vec). */
    float a = degrees * (3.14159265358979f / 180.0f), c = cosf(a), s = sinf(a);
    float x = stock_ref[0], z = stock_ref[2];
    ref[0] = x * c + z * s;
    ref[1] = stock_ref[1];
    ref[2] = -x * s + z * c;
    ref[3] = stock_ref[3];
}

void placement_install(uint8_t *exe_base, code_range text)
{
    uint8_t *hit;
    int n = scan(text, SPRITE_OFFSET_PATTERN, &hit);
    if (n != 1) {
        log_line("placement: unit sprite offset pattern: %d matches; units drawn as stock", n);
        part_off("placement");
        return;
    }
    uint8_t *load = hit + REFERENCE_LOAD;
    const uint8_t *game_ref = hook_rip_target(load, 3, 7);
    memcpy(stock_ref, game_ref, sizeof stock_ref);

    uint8_t *page = hook_alloc_near(load);
    if (!page) {
        log_line("placement: no memory near the exe; units drawn as stock");
        part_off("placement");
        return;
    }
    float *copy = (float *)page; /* the page start is 16-byte aligned, as movaps needs */
    memcpy(copy, stock_ref, sizeof stock_ref);
    int64_t disp = (int64_t)((uint8_t *)copy - (load + 7));
    if (disp != (int32_t)disp) {
        log_line("placement: copy out of reach; units drawn as stock");
        return;
    }
    int32_t disp32 = (int32_t)disp;
    if (!hook_patch(load + 3, &disp32, 4)) {
        log_line("placement: could not unprotect the reference load (error %lu); units drawn as stock",
                 GetLastError());
        part_off("placement");
        return;
    }
    ref = copy;
    log_line("placement: unit sprite offset at RVA %#llx (analysis copy: 0x35fcc0); reference "
             "(%g, %g, %g) at RVA %#llx (0x688db0) now read from %p",
             (unsigned long long)(hit - exe_base), (double)stock_ref[0], (double)stock_ref[1],
             (double)stock_ref[2], (unsigned long long)(game_ref - exe_base), (void *)copy);
}
