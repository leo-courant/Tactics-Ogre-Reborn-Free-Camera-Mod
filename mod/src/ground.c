/* After a pan, a turned view turns about a point on the ground (ticket 37).
 *
 * The game keeps its camera's target on a plane square to the stock forward
 * (docs/camera-code.md, "The left stick's pan"), so its own moves slide the
 * target along the stock line of sight, often off the ground: a pan up lifts
 * it into the air. In the stock view that's invisible. A view turned about the
 * target (ADR 0002) then turns about a point in the air, and after a turned
 * pan Reset Camera could land on sky.
 *
 * So after a left-stick pan the battle camera's view turns about the point
 * where the stock line of sight through the target meets a ground height h.
 * Every point on that line is at the middle of the stock screen, so with no
 * turn nothing changes. The height h is the map's, under the middle of the
 * screen: the face of the map mesh that line meets nearest the target
 * (hidden_sides_ray_nearest). The game doesn't look at the top of the cell it
 * centres on but one height step above it, so a target within a step of the
 * map counts as on the ground, and h is then the target's own height.
 *
 * Only until the game next moves the camera itself (the cursor past the
 * screen's edge, the next unit, AI turns, a view step): its cursor following
 * measures through View build and expects the view to move with the target.
 * About a ground point below a target that has left the ground, a move of the
 * target moves the turned view about twice as far, not the same way, and each
 * correction overshot: at 180 degrees the camera ran off the map (the user
 * chose this on 2026-12-06, option 1 of the ticket). So the pivot then goes
 * back to the target: it keeps its offset along the line of sight, moving with
 * the target, and that offset eases to nothing. The turned view shifts once,
 * while the game is moving it anyway.
 *
 * So the pivot is in one of three states:
 *   - PIVOT_TARGET: the target, as before this ticket. At a Battle's start,
 *     and once the game has moved the camera.
 *   - PIVOT_GROUND: on the line of sight at height h. From a pan's first
 *     frame on. With no turn, h is taken afresh whenever the pan moves the
 *     target (nothing shows). On a turned view h is kept while the stick
 *     pans, so the pivot slides on flat ground, which the turned view sees at
 *     the same slant from every side (keep_view.c solves the pan for that).
 *     A pan that starts on a turned view starts h at the pivot's own height,
 *     so the picture doesn't jump, and eases it toward the map's on the
 *     pan's frames only. At rest nothing moves, so turning never shifts it.
 *   - PIVOT_EASING: target + along * line of sight, moving with the target,
 *     with along easing to 0. From the game's first move after a pan.
 * Any camera the game only tries out within a frame (its keep-cursor-on-screen
 * search) turns about its own target (ground_pivot). Only the battle camera
 * (slot 0) has a pivot of its own; the action camera turns about its target.
 *
 * The Tilt (ticket 65) turns the view about the same pivot, so "turned" here
 * means a yaw or a tilt. The game's cursor following leaves the target off
 * the ground (it slides on the stock plane), and a view tilted about a target
 * in the air slides the map across the screen as it tilts. So the player's
 * tilting moves the pivot onto the ground as a pan does: at once if the view
 * was the game's own on the frame before (nothing shows), otherwise from the
 * pivot's own height, eased toward the map's on the tilting frames only. The
 * game's next move puts it back on the target as after a pan.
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

/* How quickly a pan that starts on a turned view brings the height to the
 * map's (counting pan frames only), and how quickly the pivot goes back to the
 * target once the game moves the camera: about 63% of the way in this many
 * seconds. */
#define EASE_IN_SECONDS 0.15f
#define EASE_OUT_SECONDS 0.15f
/* Closer than this (along the line of sight) the pivot is the target. */
#define EASED (0.01f)
/* The line of sight must look down at least this much (the sine of its tilt);
 * the stock views look down 30 and 84 degrees. */
#define MIN_TILT 0.2f
/* How far along the line of sight the height may be looked for, either side
 * of the target. */
#define REACH 200.0f
/* A target this near the map's height is on the ground: one height step
 * (1 / sqrt(6), docs/battle-maps.md) and a little. */
#define ON_GROUND (1.05f * 0.40824829f)

static int state = PIVOT_TARGET;
static float height, goal; /* PIVOT_GROUND */
static float along;        /* PIVOT_EASING */
static int battle_logged;
static float last_target[3], last_f[3];
static int have_last;
static volatile long pans, pans_seen, tilts, tilts_seen;
static int was_turned; /* the view on the frame before wasn't the game's own */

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

/* How far along the line of sight f the pivot is from target, in the state
 * it is in now. */
static float along_now(const float target[3], const float f[3])
{
    if (state == PIVOT_GROUND)
        return (height - target[1]) / f[1];
    if (state == PIVOT_EASING)
        return along;
    return 0.0f;
}

void ground_reset(void)
{
    state = PIVOT_TARGET;
    battle_logged = 0;
    have_last = 0;
}

void ground_note_pan(void)
{
    pans++;
}

void ground_note_tilt(void)
{
    tilts++;
}

static void ease(float *v, float to, float dt, float seconds)
{
    float k = dt / seconds;
    *v += (to - *v) * (k > 1.0f ? 1.0f : k);
}

void ground_frame(const uint8_t *cam, float turn, float tilt, float dt)
{
    float target[3], f[3], h;
    long p = pans, tl = tilts;
    int panned = p != pans_seen, tilted = tl != tilts_seen;
    pans_seen = p, tilts_seen = tl;
    int turned = turn != 0.0f || tilt != 0.0f, turned_before = was_turned;
    was_turned = turned;
    if (!line_of_sight(cam, target, f))
        return;
    float dx = target[0] - last_target[0], dy = target[1] - last_target[1], dz = target[2] - last_target[2];
    int moved = have_last && dx * dx + dy * dy + dz * dz > 1e-8f;
    /* The pivot as last shown, before this frame's move. */
    float before = have_last ? along_now(last_target, last_f) : 0.0f;
    memcpy(last_target, target, sizeof last_target);
    memcpy(last_f, f, sizeof last_f);
    have_last = 1;

    if (!battle_logged && map_height(target, f, &h)) {
        battle_logged = 1;
        log_line("ground: the map is at height %.2f under the target (%.2f, %.2f, %.2f) at the Battle's start; "
                 "a turned view turns about the target until a pan",
                 (double)h, (double)target[0], (double)target[1], (double)target[2]);
    }

    /* A pan, or the player tilting while the game leaves the camera be. */
    int tilting = tilted && !moved && !panned;
    if ((panned && (moved || state != PIVOT_GROUND)) || tilting) {
        /* Nothing shows (for a tilt: on the frame before; the tilt's first
         * step is a hair): the map's height at once. */
        if (tilting ? !turned_before : !turned) {
            if (map_height(target, f, &h)) {
                if (tilting && state != PIVOT_GROUND)
                    log_line("ground: tilt from the game's own view: pivot to the ground at once, height %.2f "
                             "(target at %.2f)",
                             (double)h, (double)target[1]);
                height = goal = h;
                state = PIVOT_GROUND;
            }
            return;
        }
        if (state != PIVOT_GROUND) {
            if (!map_height(target, f, &h))
                return;
            /* Start where the pivot is if it moved with the target, as it did
             * for the pan's move, so the picture doesn't jump. */
            float start = target[1] + before * f[1];
            log_line("ground: %s on a turned view (%.0f degrees, tilted %.1f more): pivot from %s to the ground, "
                     "height %.2f easing to %.2f",
                     tilting ? "tilt" : "pan", (double)turn, (double)tilt,
                     state == PIVOT_EASING ? "easing back" : "the target", (double)start, (double)h);
            height = start;
            goal = h;
            state = PIVOT_GROUND;
        }
        ease(&height, goal, dt, EASE_IN_SECONDS);
        return;
    }
    if (moved && state == PIVOT_GROUND) { /* the game moved the camera itself */
        if (!turned) {
            state = PIVOT_TARGET;
            return;
        }
        along = before;
        state = PIVOT_EASING;
        log_line("ground: the game moved a turned camera (%.0f degrees, tilted %.1f more): pivot back to the target, "
                 "%.2f along the line of sight, easing to it",
                 (double)turn, (double)tilt, (double)along);
    }
    if (state == PIVOT_EASING) {
        if (!turned)
            along = 0.0f;
        ease(&along, 0.0f, dt, EASE_OUT_SECONDS);
        if (fabsf(along) < EASED)
            state = PIVOT_TARGET;
    }
}

/* A target other than the one the frame's view last showed is one the game is
 * trying out within the frame: its keep-cursor-on-screen search (0x398e60)
 * places the camera on cell after cell and measures each through View build,
 * recursing until the cursor is inside the screen. The pivot belongs to the
 * shown camera, not to those, and turned about a point that far off the
 * target the cursor may be outside for every cell: the search then recursed
 * until the stack overflowed (seen on the step back from a Bird's-eye View at
 * 90 degrees, 2026-12-06). So those turn about the target, as before ticket
 * 37, which keeps the cursor where the game puts it. */
int ground_pivot(const uint8_t *cam, float out[3])
{
    float target[3], f[3];
    if (state == PIVOT_TARGET || !have_last || !line_of_sight(cam, target, f))
        return PIVOT_TARGET;
    float dx = target[0] - last_target[0], dy = target[1] - last_target[1], dz = target[2] - last_target[2];
    if (dx * dx + dy * dy + dz * dz > 1e-8f)
        return PIVOT_TARGET;
    float a = along_now(target, f);
    for (int i = 0; i < 3; i++)
        out[i] = target[i] + a * f[i];
    return state;
}
