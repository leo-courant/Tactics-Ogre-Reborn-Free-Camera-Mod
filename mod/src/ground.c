/* After a pan, a turned view turns about a point on the ground (ticket 37);
 * a player's turn turns it about the cursor (ticket 72).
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
 * A player's turn is about the cursor (ticket 72): during a Free Turn, a
 * Quarter Turn, a flick or R / T, the view turns about the vertical through
 * the cursor's cell, so the cursor keeps its place on screen. The pivot can't
 * simply be the cursor: at 0 degrees the view must be the game's own, so the
 * cursor's place at 0 is where the game's camera puts it, and a turn that
 * starts elsewhere (after a pan, a cursor move) would jump to it. So each
 * frame of the turn is the turn about the middle as above plus a slide of
 * the game's own camera that carries the middle round the cursor, the slide
 * a left-stick pan makes (orbit_step). The pivot is then a ground pivot after
 * a pan; ticket 68's outline limit cuts the slide where the middle would
 * leave the map. Reset Camera, the game's moves and the Tilt are as above.
 * This is the one place the mod writes the game's camera (ADR 0002).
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
#include <windows.h>

#include "ground.h"
#include "hidden_sides_hook.h"
#include "hook.h"
#include "keep_view.h"
#include "log.h"
#include "parts.h"
#include "yaw.h"

#define CAM_EYE 0x00
#define CAM_EYE_DEST 0x10  /* the eye a chase moves toward */
#define CAM_EYE_START 0x20 /* the eye at the start of a move */
#define CAM_TARGET 0x90
#define CAM_TARGET_DEST 0xb0 /* the target a chase moves toward */
#define CAM_TARGET_OFFSET 0xc0
#define CAM_MODE 0x18d /* 0: at rest */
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

/* The player's turns (ticket 72): ground_note_turn's count and kind, read
 * once a frame. A Free Turn's steps come between frames (the mouse's a few
 * frames apart), so a step counts for TURN_FRAMES frames, about a quarter
 * second: one turn about one cursor until the player stops. A Quarter Turn
 * counts for as long as it eases (and the frame its last step lands on). */
#define TURN_FRAMES 15
static volatile long turn_seq;
static volatile int turn_kind; /* 1: the player's turn, 0: Reset Camera */
static long turn_seq_seen;
static int turn_recent, anim_before;
static float last_turn;
static int have_turn;
/* The turn about the cursor in progress. */
static struct {
    int on, cell[2], frames, held;
    float c[3];      /* the cursor's cell, at its height */
    float from;      /* the turn it started at */
    float moved[3];  /* how far it has moved the battle camera */
    int no_cursor_logged;
} orbit;

/* The battle object (fade.c's, ADR 0008): the getter 0x345180's lea rcx,
 * [global]; the battle at +0x1b0 of the global, the cursor's cell at battle
 * +0x1cc0 (x, z as shorts). A cell's middle is at x + 0.5, z + 0.5. */
static const char BATTLE_PATTERN[] =
    "48 8D 0D ?? ?? ?? ?? E9 ?? ?? ?? ?? CC CC CC CC 48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 40 48 63 DA 48 8B "
    "F9 48 8D 54 24 20";
#define BATTLE_AT 0x1b0
#define BATTLE_CURSOR 0x1cc0
static const uint8_t *battle_global;

void ground_install(uint8_t *exe_base, code_range text)
{
    uint8_t *g;
    int n = scan(text, BATTLE_PATTERN, &g);
    if (n != 1) {
        log_line("ground: battle pattern: %d matches; turns are about the middle of the screen", n);
        part_off("ground");
        return;
    }
    battle_global = hook_rip_target(g, 3, 7);
    log_line("ground: battle global at RVA %#llx (analysis copy: 0xd6ab80): a player's turn is about the cursor",
             (unsigned long long)(battle_global - exe_base));
}

static int readable(const void *p, size_t n)
{
    MEMORY_BASIC_INFORMATION mi;
    if (!p || !VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
        return 0;
    return (const uint8_t *)p + n <= (const uint8_t *)mi.BaseAddress + mi.RegionSize;
}

/* The cursor's cell and its middle at the height of the map's top there, or 0
 * if there is no cursor on the map. */
static int cursor_point(int cell[2], float c[3])
{
    if (!battle_global)
        return 0;
    const uint8_t *battle = *(const uint8_t *const *)(battle_global + BATTLE_AT);
    if (!readable(battle, BATTLE_CURSOR + 4))
        return 0;
    cell[0] = *(const int16_t *)(battle + BATTLE_CURSOR);
    cell[1] = *(const int16_t *)(battle + BATTLE_CURSOR + 2);
    float p[3] = {(float)cell[0] + 0.5f, 1000.0f, (float)cell[1] + 0.5f}, down[3] = {0.0f, -1.0f, 0.0f}, t;
    if (!hidden_sides_ray_nearest(p, down, &t))
        return 0;
    c[0] = p[0], c[1] = p[1] - t, c[2] = p[2];
    return 1;
}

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
    orbit.on = 0;
}

void ground_note_turn(int about_cursor)
{
    turn_kind = about_cursor;
    turn_seq++;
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

/* The turn about the cursor ends: logged, and the height a later pan eases
 * to is the map's under the middle. */
static void orbit_end(const float target[3], const float f[3], float turn)
{
    float h;
    if (!orbit.on)
        return;
    orbit.on = 0;
    if (state == PIVOT_GROUND && target && map_height(target, f, &h))
        goal = h;
    log_line("ground: turn about the cursor (%d, %d) ended at %.1f degrees (from %.1f): %d frames, the battle camera "
             "moved (%.2f, %.2f, %.2f)%s",
             orbit.cell[0], orbit.cell[1], (double)turn, (double)orbit.from, orbit.frames, (double)orbit.moved[0],
             (double)orbit.moved[1], (double)orbit.moved[2], orbit.held ? ", held at the map's outline" : "");
}

/* One frame of a player's turn by dturn degrees (ticket 72): the view turns
 * about the vertical through the cursor's cell. In the mod's terms that is a
 * turn about the middle of the screen (the pivot, on the stock line of
 * sight) together with a move of the middle round the cursor: the middle q
 * goes to c + Y(dturn) (q - c). The move is made by the battle camera itself,
 * the way a pan moves it (eye and target along the plane square to the
 * forward, which an orthographic view sees as a plain shift), and the pivot
 * becomes a ground pivot at q's height, so the pivot is the new middle. The
 * composition is the old turned view turned about the cursor's vertical, so
 * the cursor keeps its place on screen exactly, the view at 0 degrees is the
 * game's own view of its own camera, and after the turn everything (pans,
 * cursor following, Reset Camera) goes on from a state ticket 37 knows: a
 * ground pivot after a pan. */
static void orbit_step(uint8_t *cam, float target[3], const float f[3], float dturn, int turned_before)
{
    float h;
    if (orbit.on && battle_global) { /* the cursor moved on: turn about its new cell */
        const uint8_t *battle = *(const uint8_t *const *)(battle_global + BATTLE_AT);
        if (readable(battle, BATTLE_CURSOR + 4) && (*(const int16_t *)(battle + BATTLE_CURSOR) != orbit.cell[0] ||
                                                    *(const int16_t *)(battle + BATTLE_CURSOR + 2) != orbit.cell[1]))
            orbit_end(target, f, fmodf(last_turn - dturn + 360.0f, 360.0f));
    }
    if (!orbit.on) {
        if (!cursor_point(orbit.cell, orbit.c)) {
            if (!orbit.no_cursor_logged) {
                orbit.no_cursor_logged = 1;
                log_line("ground: a player's turn with no cursor on the map: about the middle of the screen");
            }
            return;
        }
        orbit.on = 1;
        orbit.frames = orbit.held = 0;
        orbit.from = fmodf(last_turn - dturn + 360.0f, 360.0f);
        orbit.moved[0] = orbit.moved[1] = orbit.moved[2] = 0.0f;
        log_line("ground: turn about the cursor (%d, %d), its top at %.2f, from %.1f degrees (pivot %s)", orbit.cell[0],
                 orbit.cell[1], (double)orbit.c[1], (double)orbit.from,
                 state == PIVOT_GROUND ? "on the ground" : state == PIVOT_EASING ? "easing back" : "the target");
    }
    /* The middle now: the pivot. From the game's own view (nothing showed)
     * it goes onto the ground at once. */
    float along = along_now(target, f);
    if (!turned_before && map_height(target, f, &h))
        along = (h - target[1]) / f[1];
    float q[3], nq[3], m[9];
    for (int i = 0; i < 3; i++)
        q[i] = target[i] + along * f[i];
    float a = dturn * (3.14159265358979f / 180.0f), c = cosf(a), s = sinf(a);
    float dx = q[0] - orbit.c[0], dz = q[2] - orbit.c[2];
    nq[0] = orbit.c[0] + dx * c + dz * s;
    nq[1] = q[1];
    nq[2] = orbit.c[2] - dx * s + dz * c;
    if (yaw_camera_rotation(cam, m) && keep_view_turn_outline(cam, m, q, nq))
        orbit.held++;
    /* The move: q to nq, along the plane square to f. */
    float d[3] = {nq[0] - q[0], nq[1] - q[1], nq[2] - q[2]}, df = d[0] * f[0] + d[1] * f[1] + d[2] * f[2], p[3];
    for (int i = 0; i < 3; i++)
        p[i] = d[i] - df * f[i];
    static const int at[] = {CAM_EYE, CAM_EYE_DEST, CAM_EYE_START, CAM_TARGET, CAM_TARGET_DEST};
    for (int k = 0; k < 5; k++) {
        float *v = (float *)(cam + at[k]);
        for (int i = 0; i < 3; i++)
            v[i] += p[i];
    }
    for (int i = 0; i < 3; i++) {
        target[i] += p[i];
        orbit.moved[i] += p[i];
    }
    memcpy(last_target, target, sizeof last_target);
    if (state != PIVOT_GROUND)
        goal = q[1];
    height = q[1];
    state = PIVOT_GROUND;
    orbit.frames++;
}

void ground_frame(uint8_t *cam, float turn, float tilt, float dt, int settled)
{
    float target[3], f[3], h;
    long p = pans, tl = tilts, ts = turn_seq;
    int panned = p != pans_seen, tilted = tl != tilts_seen;
    pans_seen = p, tilts_seen = tl;
    int turned = turn != 0.0f || tilt != 0.0f, turned_before = was_turned;
    was_turned = turned;
    /* The player's turn this frame (ticket 72). */
    if (ts != turn_seq_seen) {
        turn_seq_seen = ts;
        turn_recent = TURN_FRAMES;
    }
    int anim = yaw_animating(), player = turn_kind == 1 && (turn_recent > 0 || anim || anim_before);
    anim_before = anim;
    if (turn_recent > 0)
        turn_recent--;
    float dturn = have_turn ? fmodf(turn - last_turn + 540.0f, 360.0f) - 180.0f : 0.0f;
    if (fabsf(dturn) < 1e-4f)
        dturn = 0.0f;
    last_turn = turn, have_turn = 1;
    if (!line_of_sight(cam, target, f)) {
        orbit_end(NULL, NULL, turn);
        return;
    }
    int same_f = have_last && fabsf(f[0] - last_f[0]) + fabsf(f[1] - last_f[1]) + fabsf(f[2] - last_f[2]) < 1e-5f;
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
                 "a turned view turns about the target until a pan or a player's turn",
                 (double)h, (double)target[0], (double)target[1], (double)target[2]);
    }

    /* A player's turn, the game leaving the camera be: about the cursor. */
    if (!player || !settled || moved || panned || tilted)
        orbit_end(target, f, turn);
    else if (dturn != 0.0f && same_f && cam[CAM_MODE] == 0) {
        orbit_step(cam, target, f, dturn, turned_before);
        if (orbit.on)
            return;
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
