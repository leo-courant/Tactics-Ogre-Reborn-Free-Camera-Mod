/* The Yaw Offset, applied where the game builds its view (ADR 0002, ticket 06).
 *
 * View build (RVA 0x28b200 in the analysis copy) turns a camera object into
 * the view matrix, and every consumer of the view goes through it: the frame's
 * view and projection, mouse picking, the sprites' billboard axes and the
 * keep-the-cursor-on-screen code (docs/camera-code.md). We hook its entry.
 * For the battle camera, with a Yaw Offset set, the hook hands the game's code
 * a copy of the camera in which the eye, up and forward are turned about the
 * vertical axis through the look-at target, keeping the eye's distance. The
 * game's own camera is never written. With no Yaw Offset the call goes through
 * untouched, so the game is exactly unmodded.
 *
 * What View build reads from the camera (decompiled): eye +0x00 plus offset
 * +0x30, target +0x90 plus offset +0xc0, forward +0x1a0 when the distance
 * +0x1b0 is set, up +0x60, a roll about the view axis (+0xf0 + +0xfc), and a
 * flag +0x193. Turning eye, up and forward together about the target turns
 * every path through it the same way.
 *
 * The game keeps five camera objects in an array (stride 0x1f0); the frame
 * uses the last active one. The battle camera is the first, and every View
 * build caller in the battle camera code passes it by address. We find the
 * array through the frame camera function's lea. In a Battle (ticket 07):
 *   - slot 0, the battle camera, and slot 3, the camera that follows actions
 *     and attacks, are turned;
 *   - slots 1 and 2 (story scenes and dialogue, the menus and title) are not,
 *     so story scenes play in the Default View;
 *   - slot 4 runs the game's 0.3 s move from one camera to the next, and
 *     keeps whatever was in effect.
 * Moving between turned and unturned cameras eases the turn in or out over
 * 0.3 s rather than jumping. The battle camera's active flag (+0x18f) is set
 * for the whole Battle, dialogue included, so its rise and fall mark the
 * Battle's start and end: each is a Reset Camera.
 *
 * Unit sprites pick their facing frame without looking at the camera, so the
 * hook also has facing.c turn them by the nearest quarter turn (ADR 0004).
 * Units are drawn with an offset the game derives partly from the frame's
 * view, so on the frame camera's own call the hook tells placement.c how far
 * that view is turned (ticket 15).
 *
 * The player turns the offset through Camera Mode (camera_mode.c, kbm.c):
 * a Free Turn with yaw_turn_by, Quarter Turns and Reset Camera with the eased
 * yaw_animate_by/_to below. The offset rests at any angle (ADR 0007, which
 * brought the Free Turn back in ticket 64). Ticket 06's debug keys ([ ] \)
 * were removed in ticket 10.
 *
 * The Tilt (ticket 65, ADR 0007). The player can also hold the Default View's
 * tilt anywhere from its own 30 degrees up to TILT_MAX (45), at any turn. The
 * same turned copy is tilted first: eye, up and forward turn about the
 * horizontal axis through the pivot square to the stock line of sight, then
 * about the vertical axis by the yaw. So the tilt means the same thing on
 * screen at every angle. The tilt is scaled by how far the camera's own tilt
 * is from the Bird's-eye View's: whole in the Default View, nothing in a
 * Bird's-eye View, in between during the game's 0.3 s view step, which so
 * rises from the held tilt into the Bird's-eye View and comes back down onto
 * it. The game's sprite billboards follow the view's tilt by themselves
 * (0x28b96a: built from the view View build returns; ticket 49). At 30
 * degrees the tilt is none and everything is as before ticket 65.
 */

#include <math.h>
#include <string.h>
#include <windows.h>

#include "facing.h"
#include "ground.h"
#include "hook.h"
#include "log.h"
#include "parts.h"
#include "placement.h"
#include "yaw.h"

/* View build's entry. Its first 15 bytes (mov rax,rsp; three stores of
 * callee-saved registers into the caller's shadow space) hold no RIP-relative
 * operand, so they run unchanged from the gateway. */
static const char VIEW_BUILD_PATTERN[] =
    "48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 55 41 56 41 57 48 8D 68 A1 48 81 EC D0 00 00 00 "
    "48 8B F9 0F 29 70 D8 48 8D 4D C7";
#define VIEW_BUILD_STOLEN 15

/* The frame camera function (RVA 0x28b700): picks the active camera from the
 * array and builds the frame's view and projection. lea rbx, [camera array]
 * at +0x1d. */
static const char FRAME_CAMERA_PATTERN[] =
    "48 8B C4 48 89 70 18 55 48 8D 68 A1 48 81 EC E0 00 00 00 48 89 58 08 33 F6 48 89 78 10 "
    "48 8D 1D ?? ?? ?? ?? 8B FE C7 05 ?? ?? ?? ?? FF FF FF FF";
#define FRAME_CAMERA_LEA 0x1d
/* Its call to View build for the frame's view (call rel32 at +0x9b). The
 * inverse view the sprites use is built from that call's result. */
#define FRAME_CAMERA_VIEW_CALL 0x9b

#define CAMERA_SIZE 0x1f0
#define CAMERA_SLOTS 5
#define CAM_EYE 0x00
#define CAM_EYE_OFFSET 0x30
#define CAM_UP 0x60
#define CAM_TARGET 0x90
#define CAM_TARGET_OFFSET 0xc0
#define CAM_FORWARD 0x1a0

typedef void *(*view_build_fn)(float *out, const uint8_t *camera);
static view_build_fn view_build;
static const uint8_t *battle_camera;
static const void *frame_view_return; /* return address of the frame camera's call */

/* The Yaw Offset in degrees, [0, 360). Analysis tools can find the marker with
 * memscan and set the angle directly for captures. */
static volatile struct {
    char marker[16];
    float degrees;
} yaw = {"TORFC-YAW-OFFST", 0.0f};

static float wrap360(float degrees)
{
    degrees = fmodf(degrees, 360.0f);
    if (degrees < 0.0f)
        degrees += 360.0f;
    return degrees > 359.99f || degrees < 0.01f ? 0.0f : degrees;
}

/* The shortest signed turn from a to b, in (-180, 180]. */
static float shortest(float a, float b)
{
    float d = fmodf(b - a, 360.0f);
    if (d > 180.0f)
        d -= 360.0f;
    else if (d <= -180.0f)
        d += 360.0f;
    return d;
}

/* An eased turn in progress (ticket 08): from `from`, by `by` degrees, over
 * `seconds`. The offset is logged once it stops changing (frame_view_started). */
static struct {
    int on, from_rest;
    float from, by, t, seconds;
    float now; /* where it is, not wrapped to [0, 360), so the turn left is exact */
} anim;
static int offset_moved;
/* The pad may be read on another thread than the one building the view. */
static CRITICAL_SECTION lock;
static int lock_ready;
#define LOCK() (lock_ready ? EnterCriticalSection(&lock) : (void)0)
#define UNLOCK() (lock_ready ? LeaveCriticalSection(&lock) : (void)0)

/* The Tilt: how far the Default View looks down, in degrees below the
 * horizontal, [TILT_MIN, TILT_MAX]. TILT_MIN is the game's own. Analysis
 * tools can set it through the marker (tools/memscan/tilt.py). */
#define TILT_MIN 30.0f
#define TILT_MAX 45.0f
static volatile struct {
    char marker[16];
    float degrees;
} tilt = {"TORFC-TILT-DEGS", TILT_MIN};

/* Reset Camera's eased tilt back to TILT_MIN. */
static struct {
    int on;
    float from, to, t, seconds;
} tilt_anim;

static void set_yaw_quiet(float degrees)
{
    float d = wrap360(degrees);
    if (d != yaw.degrees)
        offset_moved = 1;
    yaw.degrees = d;
}

static void set_yaw(float degrees)
{
    LOCK();
    anim.on = 0;
    set_yaw_quiet(degrees);
    UNLOCK();
}

float yaw_target_degrees(void)
{
    LOCK();
    float t = anim.on ? wrap360(anim.from + anim.by) : yaw.degrees;
    UNLOCK();
    return t;
}

void yaw_turn_by(float degrees)
{
    LOCK();
    set_yaw(yaw.degrees + degrees);
    UNLOCK();
}

/* 0.3 s for a quarter turn, as the game's own view step; shorter turns
 * (what is left of one) are quicker, longer ones (Reset Camera from 180,
 * chained Quarter Turns) slower. */
#define QUARTER_TURN_SECONDS 0.3f

void yaw_animate_by(float degrees)
{
    LOCK();
    float left = anim.on ? anim.from + anim.by - anim.now : 0.0f;
    anim.from_rest = !anim.on;
    anim.from = anim.on ? anim.now : yaw.degrees;
    anim.now = anim.from;
    anim.by = left + degrees;
    anim.t = 0.0f;
    float s = QUARTER_TURN_SECONDS * sqrtf(fabsf(anim.by) / 90.0f);
    anim.seconds = s < 0.12f ? 0.12f : s > 0.5f ? 0.5f : s;
    anim.on = fabsf(anim.by) > 0.01f;
    UNLOCK();
}

void yaw_animate_to(float degrees)
{
    LOCK();
    yaw_animate_by(shortest(yaw_target_degrees(), degrees));
    UNLOCK();
}

int yaw_animating(void)
{
    return anim.on;
}

static void step_animation(float dt)
{
    LOCK();
    if (!anim.on) {
        UNLOCK();
        return;
    }
    anim.t += dt;
    float u = anim.t >= anim.seconds ? 1.0f : anim.t / anim.seconds;
    /* From rest, ease in and out; from a turn already moving, ease out only. */
    float e = anim.from_rest ? u * u * (3.0f - 2.0f * u) : 1.0f - (1.0f - u) * (1.0f - u);
    anim.now = anim.from + anim.by * e;
    set_yaw_quiet(anim.now);
    if (u >= 1.0f)
        anim.on = 0;
    UNLOCK();
}

static void step_tilt_animation(float dt)
{
    LOCK();
    if (tilt_anim.on) {
        tilt_anim.t += dt;
        float u = tilt_anim.t >= tilt_anim.seconds ? 1.0f : tilt_anim.t / tilt_anim.seconds;
        float e = u * u * (3.0f - 2.0f * u);
        tilt.degrees = u >= 1.0f ? tilt_anim.to : tilt_anim.from + (tilt_anim.to - tilt_anim.from) * e;
        if (u >= 1.0f)
            tilt_anim.on = 0;
    }
    UNLOCK();
}

/* v turned by the row-major 3x3 rotation m. With m a pure yaw (the tilt
 * none) this is exactly the turn before ticket 65: x c + z s, y, -x s + z c. */
static void mat_apply(const float m[9], float *v)
{
    float x = v[0], y = v[1], z = v[2];
    v[0] = m[0] * x + m[1] * y + m[2] * z;
    v[1] = m[3] * x + m[4] * y + m[5] * z;
    v[2] = m[6] * x + m[7] * y + m[8] * z;
}

/* A turned copy of the camera: the eye goes round the pivot by the rotation m
 * (yaw_camera_rotation: the tilt, then the yaw about the vertical axis), and
 * up and forward turn with it. The pivot is the look-at target, or for the
 * battle camera the ground point on the stock line of sight through it
 * (ground.c, ticket 37), in which case the target turns round it too. The
 * effective eye and target are the stored ones plus their offsets, as View
 * build adds them. */
static void turn_camera(uint8_t *cam, const float m[9], const float *ground)
{
    float *eye = (float *)(cam + CAM_EYE), *eye_off = (float *)(cam + CAM_EYE_OFFSET);
    float *target = (float *)(cam + CAM_TARGET), *target_off = (float *)(cam + CAM_TARGET_OFFSET);
    float pivot[3], rel[3], trel[3];
    for (int i = 0; i < 3; i++) {
        pivot[i] = ground ? ground[i] : target[i] + target_off[i];
        rel[i] = eye[i] + eye_off[i] - pivot[i];
        trel[i] = target[i] + target_off[i] - pivot[i];
    }
    mat_apply(m, rel);
    for (int i = 0; i < 3; i++)
        eye[i] = pivot[i] + rel[i] - eye_off[i];
    if (ground) {
        mat_apply(m, trel);
        for (int i = 0; i < 3; i++)
            target[i] = pivot[i] + trel[i] - target_off[i];
    }
    mat_apply(m, (float *)(cam + CAM_UP));
    mat_apply(m, (float *)(cam + CAM_FORWARD));
}

/* Logs each camera object View build is given, once, for ticket 07. */
static void note_camera(const uint8_t *cam)
{
    static const uint8_t *seen[16];
    static int n;
    for (int i = 0; i < n; i++)
        if (seen[i] == cam)
            return;
    if (n == 16)
        return;
    seen[n++] = cam;
    ptrdiff_t d = cam - battle_camera;
    if (d >= 0 && d < CAMERA_SIZE * CAMERA_SLOTS && d % CAMERA_SIZE == 0)
        log_line("yaw: View build used camera slot %d%s", (int)(d / CAMERA_SIZE),
                 d == 0 ? " (the battle camera: turned)" : " (not turned)");
    else
        log_line("yaw: View build used a camera outside the array at %p (not turned)", (const void *)cam);
}

/* Tilt of the camera below the horizontal, as the sine: 0.5 in the Default
 * View (30 degrees), 0.995 in a Bird's-eye View (about 84 degrees). View build
 * uses the stored forward when the distance is set, else target - eye. */
#define CAM_DISTANCE 0x1b0
#define TILT_DEFAULT 0.5f
#define TILT_BIRDS_EYE 0.995f

static float tilt_sine(const uint8_t *cam)
{
    float f[3], dist;
    memcpy(&dist, cam + CAM_DISTANCE, 4);
    if (dist != 0.0f) {
        memcpy(f, cam + CAM_FORWARD, sizeof f);
    } else {
        const float *e = (const float *)(cam + CAM_EYE), *t = (const float *)(cam + CAM_TARGET);
        for (int i = 0; i < 3; i++)
            f[i] = t[i] - e[i];
    }
    float len = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    return len > 0.0f ? -f[1] / len : TILT_DEFAULT;
}

/* The Quarter Angle nearest the Yaw Offset, keeping the current one until the
 * offset is 5 degrees past the halfway point, so 45 degrees doesn't flicker. */
static float nearest_quarter(float degrees)
{
    static int q;
    float d = degrees - (float)q * 90.0f;
    while (d > 180.0f)
        d -= 360.0f;
    while (d < -180.0f)
        d += 360.0f;
    if (d < -50.0f || d > 50.0f)
        q = (int)((degrees + 45.0f) / 90.0f) & 3;
    return (float)q * 90.0f;
}

/* How far to turn the battle camera's view this frame. In the Default View,
 * the Yaw Offset. In a Bird's-eye View, the nearest Quarter Angle, so the grid
 * stays square with the screen (GLOSSARY, Bird's-eye View). In between, while
 * the game animates a view step, it blends by the camera's tilt. */
static float view_turn(const uint8_t *cam, float offset)
{
    if (offset == 0.0f)
        return 0.0f;
    float t = (tilt_sine(cam) - TILT_DEFAULT) / (TILT_BIRDS_EYE - TILT_DEFAULT);
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    float d = nearest_quarter(offset) - offset;
    while (d > 180.0f)
        d -= 360.0f;
    while (d < -180.0f)
        d += 360.0f;
    float turn = fmodf(offset + t * d + 360.0f, 360.0f);
    return turn > 359.99f || turn < 0.01f ? 0.0f : turn;
}

/* How much of the Tilt this camera gets: 1 at the Default View's tilt (or
 * less), 0 at the Bird's-eye View's, linear in degrees between. The view
 * seen, stock + held tilt * share, then only ever rises during a view step
 * into a Bird's-eye View (TILT_MAX is well below the Bird's-eye View's). */
#define TILT_BIRDS_EYE_DEGREES 84.2894f /* asin(0.995) */

static float tilt_share(const uint8_t *cam)
{
    float sn = tilt_sine(cam);
    sn = sn < -1.0f ? -1.0f : sn > 1.0f ? 1.0f : sn;
    float stock = asinf(sn) * (180.0f / 3.14159265358979f);
    float u = (TILT_BIRDS_EYE_DEGREES - stock) / (TILT_BIRDS_EYE_DEGREES - TILT_MIN);
    return u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
}

static float clamp_tilt(float d)
{
    return d < TILT_MIN ? TILT_MIN : d > TILT_MAX ? TILT_MAX : d;
}

float yaw_tilt_degrees(void)
{
    return tilt.degrees;
}

int yaw_tilt_by(float degrees)
{
    /* Only in the Default View at rest: a Bird's-eye View has its own tilt,
     * and the held one comes back with the Default View. */
    if (!battle_camera || tilt_share(battle_camera) < 0.999f)
        return 0;
    LOCK();
    tilt_anim.on = 0;
    tilt.degrees = clamp_tilt(tilt.degrees + degrees);
    UNLOCK();
    return 1;
}

void yaw_tilt_animate_to(float degrees)
{
    LOCK();
    float to = clamp_tilt(degrees), from = tilt.degrees;
    tilt_anim.on = fabsf(to - from) > 0.001f;
    tilt_anim.from = from, tilt_anim.to = to, tilt_anim.t = 0.0f;
    float s = 0.3f * sqrtf(fabsf(to - from) / (TILT_MAX - TILT_MIN));
    tilt_anim.seconds = s < 0.12f ? 0.12f : s;
    if (!tilt_anim.on)
        tilt.degrees = to;
    UNLOCK();
}

/* The rotation View build gives a camera, as a row-major 3x3 matrix: the tilt
 * by tilt_degrees about the horizontal axis square to the stock line of
 * sight (a positive angle looks further down), then the yaw about the
 * vertical axis. 0 when it is none (m untouched). */
static int rotation_for(const uint8_t *cam, float yaw_degrees, float tilt_degrees, float m[9])
{
    if (yaw_degrees == 0.0f && tilt_degrees == 0.0f)
        return 0;
    float a = yaw_degrees * (3.14159265358979f / 180.0f), c = cosf(a), s = sinf(a);
    /* The yaw, the same sense as tools/memscan/turn.py: x' = x c + z s,
     * z' = -x s + z c. */
    float y[9] = {c, 0.0f, s, 0.0f, 1.0f, 0.0f, -s, 0.0f, c};
    if (tilt_degrees == 0.0f) {
        memcpy(m, y, sizeof y);
        return 1;
    }
    float f[3], dist;
    memcpy(&dist, cam + CAM_DISTANCE, 4);
    if (dist != 0.0f) {
        memcpy(f, cam + CAM_FORWARD, sizeof f);
    } else {
        const float *e = (const float *)(cam + CAM_EYE), *tg = (const float *)(cam + CAM_TARGET);
        for (int i = 0; i < 3; i++)
            f[i] = tg[i] - e[i];
    }
    float hn = sqrtf(f[0] * f[0] + f[2] * f[2]);
    if (!(hn > 1e-4f)) { /* looking straight down: no axis */
        if (yaw_degrees == 0.0f)
            return 0;
        memcpy(m, y, sizeof y);
        return 1;
    }
    /* Axis k = Y x h, h the line of sight laid flat: turning about it by a
     * positive angle takes h down, since k x h = -Y (Rodrigues). */
    float k[3] = {f[2] / hn, 0.0f, -f[0] / hn};
    float b = tilt_degrees * (3.14159265358979f / 180.0f), cb = cosf(b), sb = sinf(b), v = 1.0f - cb;
    float t[9] = {
        cb + k[0] * k[0] * v,        k[0] * k[1] * v - k[2] * sb, k[0] * k[2] * v + k[1] * sb,
        k[1] * k[0] * v + k[2] * sb, cb + k[1] * k[1] * v,        k[1] * k[2] * v - k[0] * sb,
        k[2] * k[0] * v - k[1] * sb, k[2] * k[1] * v + k[0] * sb, cb + k[2] * k[2] * v,
    };
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            m[i * 3 + j] = y[i * 3 + 0] * t[0 * 3 + j] + y[i * 3 + 1] * t[1 * 3 + j] + y[i * 3 + 2] * t[2 * 3 + j];
    return 1;
}

#define CAM_ACTIVE 0x18f
#define ACTION_SLOT 3
#define TRANSITION_SLOT 4
#define EASE_SECONDS 0.3f

static float last_view_turn, last_view_tilt;
static float frame_to_eye[3];
static int frame_to_eye_set;
static float context = 0.0f; /* 0 = unturned camera in use, 1 = turned; eased */
static float context_target = 0.0f;

float yaw_offset_degrees(void)
{
    return yaw.degrees;
}

int yaw_frame_to_eye(float out[3])
{
    memcpy(out, frame_to_eye, sizeof frame_to_eye);
    return frame_to_eye_set;
}

float yaw_view_degrees(void)
{
    return last_view_turn;
}

static int slot_of(const uint8_t *cam)
{
    ptrdiff_t d = cam - battle_camera;
    return d >= 0 && d < CAMERA_SIZE * CAMERA_SLOTS && d % CAMERA_SIZE == 0 ? (int)(d / CAMERA_SIZE) : -1;
}

/* The turn for this camera now: its view turn, scaled by how far the turned
 * context has eased in, the short way round. */
static float turn_for(const uint8_t *cam)
{
    if (context <= 0.0f || slot_of(cam) < 0)
        return 0.0f;
    float t = view_turn(cam, yaw.degrees);
    if (t > 180.0f)
        t -= 360.0f;
    t *= context;
    if (t < 0.0f)
        t += 360.0f;
    return t > 359.99f || t < 0.01f ? 0.0f : t;
}

float yaw_camera_turn(const uint8_t *cam)
{
    return turn_for(cam);
}

/* The tilt for this camera now, in degrees past the game's own: the held
 * Tilt, by the camera's share of it, scaled as the yaw by the context. */
static float tilt_for(const uint8_t *cam)
{
    if (context <= 0.0f || slot_of(cam) < 0 || tilt.degrees <= TILT_MIN)
        return 0.0f;
    float t = (tilt.degrees - TILT_MIN) * tilt_share(cam) * context;
    return t < 0.001f ? 0.0f : t;
}

float yaw_camera_tilt(const uint8_t *cam)
{
    return tilt_for(cam);
}

float yaw_view_tilt(void)
{
    return last_view_tilt;
}

int yaw_camera_rotation(const uint8_t *cam, float m[9])
{
    return rotation_for(cam, turn_for(cam), tilt_for(cam), m);
}

int yaw_ground_pivot(const uint8_t *cam, float out[3])
{
    return cam == battle_camera ? ground_pivot(cam, out) : PIVOT_TARGET;
}

/* Logs each change of the camera the frame's view comes from. */
static void note_frame_camera(const uint8_t *cam)
{
    static const uint8_t *last;
    static DWORD since;
    if (cam == last)
        return;
    DWORD now = GetTickCount();
    int slot = slot_of(cam);
    log_line("yaw: frame view from camera slot %d%s, after %.1f s on the last one", slot,
             slot == 0 ? " (battle camera)" : "", last ? (double)(now - since) / 1000.0 : 0.0);
    last = cam, since = now;
}

/* Battle start and end: the battle camera's active flag rising or falling. */
static void watch_battle(void)
{
    static int was_active = -1;
    int active = battle_camera[CAM_ACTIVE] != 0;
    if (was_active >= 0 && active != was_active) {
        log_line("yaw: battle camera %s: Reset Camera", active ? "activated (Battle start)" : "released (Battle end)");
        set_yaw(0.0f);
        LOCK();
        tilt_anim.on = 0;
        tilt.degrees = TILT_MIN;
        UNLOCK();
        context = context_target = 0.0f;
    }
    was_active = active;
}

/* Once a frame, on the frame's own view: update the context and tell unit
 * facing and placement how far this view turns. */
static void frame_view_started(const uint8_t *cam)
{
    static LARGE_INTEGER freq, last;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    float dt = last.QuadPart ? (float)(now.QuadPart - last.QuadPart) / (float)freq.QuadPart : 0.0f;
    last = now;
    if (dt > 0.1f)
        dt = 0.1f;

    step_animation(dt);
    step_tilt_animation(dt);
    note_frame_camera(cam);
    watch_battle();
    static float logged = 0.0f;
    if (offset_moved) {
        offset_moved = 0;
    } else if (yaw.degrees != logged) {
        logged = yaw.degrees;
        log_line("yaw offset: %.0f degrees", (double)logged);
    }
    { /* the Tilt, once it has stayed put for a quarter second */
        static float tilt_logged = TILT_MIN, tilt_seen = TILT_MIN, still;
        if (tilt.degrees != tilt_seen) {
            tilt_seen = tilt.degrees;
            still = 0.0f;
        } else if (tilt_seen != tilt_logged && (still += dt) >= 0.25f) {
            tilt_logged = tilt_seen;
            log_line("tilt: %.1f degrees", (double)tilt_logged);
        }
    }
    int slot = slot_of(cam);
    if (slot == 0 || slot == ACTION_SLOT)
        context_target = 1.0f;
    else if (slot != TRANSITION_SLOT)
        context_target = 0.0f;
    float step = dt / EASE_SECONDS;
    if (context < context_target)
        context = context + step > context_target ? context_target : context + step;
    else if (context > context_target)
        context = context - step < context_target ? context_target : context - step;

    last_view_turn = turn_for(cam);
    last_view_tilt = tilt_for(cam);
    { /* the direction toward the eye, as View build will see it (ticket 21) */
        const float *eye = (const float *)(cam + CAM_EYE), *eye_off = (const float *)(cam + CAM_EYE_OFFSET);
        const float *target = (const float *)(cam + CAM_TARGET), *target_off = (const float *)(cam + CAM_TARGET_OFFSET);
        float d[3], n = 0.0f, m[9];
        for (int i = 0; i < 3; i++) {
            d[i] = eye[i] + eye_off[i] - target[i] - target_off[i];
            n += d[i] * d[i];
        }
        if (rotation_for(cam, last_view_turn, last_view_tilt, m))
            mat_apply(m, d);
        if (n > 1e-6f) {
            n = sqrtf(n);
            for (int i = 0; i < 3; i++)
                frame_to_eye[i] = d[i] / n;
            frame_to_eye_set = 1;
        }
    }
    if (battle_camera[CAM_ACTIVE]) /* in a Battle: its map is the one loaded */
        ground_frame((uint8_t *)battle_camera, turn_for(battle_camera), tilt_for(battle_camera), dt,
                     slot == 0 && context >= 1.0f);
    else
        ground_reset();
    facing_update(last_view_turn);
    placement_view_turned(last_view_turn);
}

static int hold_stock;

void yaw_hold_stock(int on)
{
    hold_stock = on;
}

const uint8_t *yaw_battle_camera(void)
{
    return battle_camera;
}

int yaw_battle_on(void)
{
    return battle_camera ? battle_camera[CAM_ACTIVE] != 0 : -1;
}

static void *view_build_hook(float *out, const uint8_t *cam)
{
    note_camera(cam);
    if (frame_view_return ? __builtin_return_address(0) == frame_view_return : cam == battle_camera)
        frame_view_started(cam);
    float m[9];
    if ((hold_stock && cam == battle_camera) || !yaw_camera_rotation(cam, m))
        return view_build(out, cam);
    _Alignas(16) uint8_t copy[CAMERA_SIZE];
    memcpy(copy, cam, CAMERA_SIZE);
    float ground[3];
    turn_camera(copy, m, yaw_ground_pivot(cam, ground) != PIVOT_TARGET ? ground : NULL);
    return view_build(out, copy);
}

void yaw_install(uint8_t *exe_base, code_range text)
{
    InitializeCriticalSection(&lock);
    lock_ready = 1;
    uint8_t *frame, *entry;
    int n = scan(text, FRAME_CAMERA_PATTERN, &frame);
    if (n != 1) {
        log_line("yaw: frame camera pattern: %d matches; Yaw Offset off", n);
        part_off("yaw");
        return;
    }
    n = scan(text, VIEW_BUILD_PATTERN, &entry);
    if (n != 1) {
        log_line("yaw: View build pattern: %d matches; Yaw Offset off", n);
        part_off("yaw");
        return;
    }
    battle_camera = hook_rip_target(frame + FRAME_CAMERA_LEA, 3, 7);
    uint8_t *view_call = frame + FRAME_CAMERA_VIEW_CALL;
    if (view_call[0] == 0xE8 && hook_rel32_target(view_call) == entry)
        frame_view_return = view_call + 5;
    else {
        log_line("yaw: the frame camera's View build call isn't at +%#x; units drawn as stock when turned",
                 FRAME_CAMERA_VIEW_CALL);
        part_off("yaw");
    }

    /* Page near the exe: [0] jump to the hook; [16] the gateway, which runs
     * the stolen bytes and jumps back into View build after them. */
    uint8_t *page = hook_alloc_near(entry);
    if (!page) {
        log_line("yaw: no memory near the exe for the jump; Yaw Offset off");
        part_off("yaw");
        return;
    }
    hook_write_jmp_abs(page, (const void *)view_build_hook);
    uint8_t *gateway = page + 16;
    memcpy(gateway, entry, VIEW_BUILD_STOLEN);
    hook_write_jmp_abs(gateway + VIEW_BUILD_STOLEN, entry + VIEW_BUILD_STOLEN);
    view_build = (view_build_fn)(void *)gateway;

    int64_t rel = (int64_t)(page - (entry + 5));
    if (rel != (int32_t)rel) {
        log_line("yaw: jump out of reach; Yaw Offset off");
        part_off("yaw");
        return;
    }
    uint8_t patch[VIEW_BUILD_STOLEN];
    memset(patch, 0x90, sizeof patch); /* nop out the rest of the stolen bytes */
    patch[0] = 0xE9;
    int32_t rel32 = (int32_t)rel;
    memcpy(patch + 1, &rel32, 4);
    if (!hook_patch(entry, patch, sizeof patch)) {
        log_line("yaw: could not unprotect View build (error %lu); Yaw Offset off", GetLastError());
        part_off("yaw");
        return;
    }
    log_line("yaw: View build at RVA %#llx (analysis copy: 0x28b200) hooked; battle camera at RVA %#llx "
             "(0xce1c30); offset at %p, tilt at %p",
             (unsigned long long)(entry - exe_base), (unsigned long long)(battle_camera - exe_base),
             (void *)&yaw.degrees, (void *)&tilt.degrees);
}
