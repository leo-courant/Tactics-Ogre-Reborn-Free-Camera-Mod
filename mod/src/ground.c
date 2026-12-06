/* A turned view turns about a point on the ground (ticket 37).
 *
 * The game keeps its camera's target on a plane square to the stock forward
 * (docs/camera-code.md, "The left stick's pan"), so its own moves slide the
 * target along the stock line of sight, often off the ground: a pan up lifts
 * it into the air. In the stock view that's invisible. A view turned about the
 * target (ADR 0002) then turns about a point in the air, and after a turned
 * pan Reset Camera could land on sky.
 *
 * So the battle camera's view turns about the point where the stock line of
 * sight through the target meets a ground height h. Every point on that line
 * is at the middle of the stock screen, so with no turn nothing changes. The
 * height h is the map's, under the middle of the screen: the face of the map
 * mesh that line meets nearest the target (hidden_sides_ray_nearest).
 *
 * The game doesn't look at the top of the cell it centres on but one height
 * step above it (seen at Almorica: target 4 steps high on a cell whose top is
 * 3). So a target within a step of the map counts as on the ground, and h is
 * then the target's own height: at rest on a unit the view turns about the
 * target, as it did before this ticket, and the unit stays where it is on
 * screen. Without that the view turned about the cell's far corner.
 *
 * The height is
 *   - taken afresh whenever the target moves with no turn (nothing shows);
 *   - kept while the left stick pans a turned view, so the pivot slides on
 *     flat ground, which the turned view sees at the same slant from every
 *     side (keep_view.c solves the pan for that);
 *   - eased toward the map's height while the game moves a turned camera
 *     itself (the cursor leaving the screen, the next unit, AI turns), so it
 *     drifts only while the view is moving anyway;
 *   - left alone while the camera rests, so turning never shifts it.
 * It is the shown camera's: a camera the game only tries out within a frame
 * (its keep-cursor-on-screen search) turns about its target (ground_pivot).
 * Only the battle camera (slot 0) has a ground point; the action camera turns
 * about its target as before.
 */

#include <math.h>
#include <string.h>

#include "ground.h"
#include "hidden_sides_hook.h"
#include "log.h"

#define CAM_EYE 0x00
#define CAM_TARGET 0x90
#define CAM_TARGET_OFFSET 0xc0
#define CAM_FORWARD 0x1a0
#define CAM_DISTANCE 0x1b0

/* How quickly the height follows the map while the game moves a turned
 * camera: about 63% of the way in this many seconds. */
#define EASE_SECONDS 0.15f
/* The line of sight must look down at least this much (the sine of its tilt);
 * the stock views look down 30 and 84 degrees. */
#define MIN_TILT 0.2f
/* How far along the line of sight the height may be looked for, either side
 * of the target. */
#define REACH 200.0f
/* A target this near the map's height is on the ground: one height step
 * (1 / sqrt(6), docs/battle-maps.md) and a little. */
#define ON_GROUND (1.05f * 0.40824829f)

static float height;
static int have_height;
static float last_target[3];
static volatile long pans, pans_seen;

static float dot3(const float *a, const float *b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/* The target as View build sees it, and the unit stock forward. */
static int line_of_sight(const uint8_t *cam, float target[3], float f[3])
{
    const float *t = (const float *)(cam + CAM_TARGET), *to = (const float *)(cam + CAM_TARGET_OFFSET);
    float dist;
    memcpy(&dist, cam + CAM_DISTANCE, 4);
    for (int i = 0; i < 3; i++)
        target[i] = t[i] + to[i];
    if (dist != 0.0f) {
        memcpy(f, cam + CAM_FORWARD, 3 * sizeof(float));
    } else {
        const float *e = (const float *)(cam + CAM_EYE);
        for (int i = 0; i < 3; i++)
            f[i] = target[i] - e[i];
    }
    float n = sqrtf(dot3(f, f));
    if (!(n > 1e-6f))
        return 0;
    for (int i = 0; i < 3; i++)
        f[i] /= n;
    return f[1] < -MIN_TILT;
}

/* The map's height on the line of sight through target, nearest the target;
 * the target's own height when it is on the ground. */
static int map_height(const float target[3], const float f[3], float *h)
{
    float t;
    if (!hidden_sides_ray_nearest(target, f, &t) || fabsf(t) > REACH)
        return 0;
    *h = target[1] + t * f[1];
    if (fabsf(*h - target[1]) <= ON_GROUND)
        *h = target[1];
    return 1;
}

void ground_reset(void)
{
    have_height = 0;
}

void ground_note_pan(void)
{
    pans++;
}

void ground_frame(const uint8_t *cam, float turn, float dt)
{
    float target[3], f[3], h;
    long p = pans;
    int panned = p != pans_seen;
    pans_seen = p;
    if (!line_of_sight(cam, target, f))
        return;
    float dx = target[0] - last_target[0], dy = target[1] - last_target[1], dz = target[2] - last_target[2];
    int moved = dx * dx + dy * dy + dz * dz > 1e-8f;
    memcpy(last_target, target, sizeof last_target);
    if (have_height && (!moved || (turn != 0.0f && panned)))
        return;
    if (!map_height(target, f, &h))
        return;
    if (!have_height || turn == 0.0f) {
        if (!have_height)
            log_line("ground: turned views turn about the map at height %.2f under the target (%.2f, %.2f, %.2f)",
                     (double)h, (double)target[0], (double)target[1], (double)target[2]);
        height = h;
        have_height = 1;
        return;
    }
    float k = dt / EASE_SECONDS;
    height += (h - height) * (k > 1.0f ? 1.0f : k);
}

/* A target other than the one the frame's view last showed is one the game is
 * trying out within the frame: its keep-cursor-on-screen search (0x398e60)
 * places the camera on cell after cell and measures each through View build,
 * recursing until the cursor is inside the screen. The kept height belongs to
 * the shown camera, not to those, and turned about a point that far off the
 * target the cursor may be outside for every cell: the search then recursed
 * until the stack overflowed (seen on the step back from a Bird's-eye View at
 * 90 degrees, 2026-12-06). So those turn about the target, as before ticket
 * 37, which keeps the cursor where the game puts it. */
int ground_pivot(const uint8_t *cam, float out[3])
{
    float target[3], f[3];
    if (!have_height || !line_of_sight(cam, target, f))
        return 0;
    float dx = target[0] - last_target[0], dy = target[1] - last_target[1], dz = target[2] - last_target[2];
    if (dx * dx + dy * dy + dz * dz > 1e-8f)
        return 0;
    float along = (height - target[1]) / f[1];
    for (int i = 0; i < 3; i++)
        out[i] = target[i] + along * f[i];
    return 1;
}
