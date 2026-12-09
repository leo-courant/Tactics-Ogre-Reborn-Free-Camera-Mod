/* The camera's own moves follow the turned screen (ticket 22).
 *
 * Two of the game's camera moves work out a shift on screen through the
 * frame's view, which View build turns (ADR 0002), and then carry it out
 * along the game camera's own right and up vectors, which are never turned.
 * Once the view is turned the two disagree: the move goes off at the Yaw
 * Offset's angle from where it should. Where the game then corrects the move
 * on screen, the correction feeds itself: at 180 degrees every frame pushes
 * further the wrong way and the camera runs off the map to 1e14.
 *
 *   - The left stick's pan. The camera input (RVA 0x3a7cc0 in the analysis
 *     copy) starts a one-frame move, mode 4 of the camera update (0x2914a0),
 *     with the stick as a shift in screen pixels (camera +0x114, +0x118).
 *     Before the update runs, the frame's camera code (0x2925f0) cuts that
 *     shift so the middle of the screen stays over the map's box on screen
 *     (0x28a740), measured through the turned view. Mode 4 then moves the eye
 *     by right * x - up * y. The box on screen is also wrong once turned
 *     (screen_box_hook below), and its top is air at a turned view's far
 *     corner (ticket 47, the map's shape below). Since ticket 68 a turned
 *     view's pan stops at the map's outline on screen, not that box
 *     (outline_cut below).
 *   - Keeping a point in a box in the middle of the screen (0x3a3640, called
 *     from 0x3a7280): it measures in the turned view how far the point is
 *     outside, pushes the eye along right and up, and hands eye + push to "eye
 *     from point" (0x290dc0) to start a chase (mode 2). Not yet seen running
 *     in a test.
 *   - The cursor following (ticket 41). The cursor move (0x35f110), on each
 *     step of the cursor, measures how far the new cell is outside the
 *     screen's margins (0x397680, through the frame's turned matrix), pushes
 *     the eye by that along the stock right (0x290e90) and up, and hands eye
 *     + push to "eye from view" (0x290e20, call at 0x35f3a4) to start a chase.
 *     At 180 degrees the push moved the picture the opposite way on screen, so
 *     the cursor ended further out and the next push was twice as big: the
 *     camera ran off the map after a few presses.
 *
 * Ticket 72 adds no move of the game's: a player's turn slides the battle
 * camera round the cursor (ground.c), and keep_view_turn_outline holds that
 * slide at the map's outline as outline_cut holds a pan.
 *
 * In both we replace the push along the stock axes with the push that gives
 * the same shift on the turned screen. The game keeps its target on a plane
 * square to the stock forward, so the push has to lie in that plane.
 *   - Since ticket 37, once a pan has begun, the battle camera's view turns
 *     about the ground point on the stock line of sight through the target
 *     (ground.c). A push moves that point across the ground, which the turned
 *     view sees at the same slant from every side, so the solve is exact at
 *     every angle.
 *   - Turned about the target (the pan's first frame, the game's own moves, no
 *     map yet), the turned screen sees the plane
 *     foreshortened (edge-on near 110 and 250 degrees in the Default View), so
 *     we solve by damped least squares: exact where the plane faces the view,
 *     never more than a few times the game's push where it doesn't, and always
 *     a step the right way.
 *   - The game's own moves (the keep-point box, the cursor following) always
 *     use the solve about the target: from the move's first frame the pivot
 *     moves with the target (PIVOT_EASING, ground.c), even if it was on the
 *     ground when the move was worked out.
 *   - The Tilt (ticket 65) is part of the same rotation: the view is tilted
 *     about the pivot before it is turned (yaw_camera_rotation). The solves
 *     take the whole rotation, so a tilted view at 0 degrees is corrected too
 *     (the stock push would land short there, by the cosine of the extra
 *     tilt).
 *
 * For the pan we hook the camera update's entry and, for the one call, hand
 * mode 4 the solved shift in place of the game's, putting the game's back
 * afterwards. For the box we redirect the eye-from-point call, and for the
 * cursor following the cursor move's eye-from-view call. With no turn each
 * goes through untouched.
 */

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "ground.h"
#include "hidden_sides_hook.h"
#include "hook.h"
#include "keep_view.h"
#include "log.h"
#include "yaw.h"

/* The tail of the keep-on-screen function: push + eye, eye from point
 * (call at +0x22), the speed, the chase (call at +0x39). Unique in .text. */
static const char EYE_FROM_POINT_CALL_PATTERN[] =
    "4D 8B C6 48 8D 54 24 40 48 8D 4C 24 40 E8 ?? ?? ?? ?? 4D 8D 86 A0 01 00 00 48 8D 54 24 40 "
    "48 8D 4D 80 E8 ?? ?? ?? ?? F3 0F 10 1D ?? ?? ?? ?? 48 8B D0 41 0F 28 D7 49 8B CE E8 ?? ?? ?? ?? "
    "0F 28 BC 24 10 01 00 00";
#define EYE_FROM_POINT_CALL 0x22

/* Camera update (RVA 0x2914a0, docs/camera-code.md). Its first 16 bytes (mov
 * r11,rsp; push rbp; push rdi; lea rbp,[r11-0x5f]; sub rsp,0xb8) hold no
 * RIP-relative operand. */
static const char CAMERA_UPDATE_PATTERN[] =
    "4C 8B DC 55 57 49 8D 6B A1 48 81 EC B8 00 00 00 0F BE 81 8D 01 00 00 48 8B F9 FF C8 41 0F 29 73 D8 "
    "0F 28 F1 83 F8 07 0F 87 ?? ?? ?? ??";
#define CAMERA_UPDATE_STOLEN 16
/* Mode 4's load of its scale k (movss xmm2,[rip+disp32]; analysis copy
 * 0x2918ff, the global 0xce4990): it moves the eye by (R x - U y) t k. */
#define CAMERA_UPDATE_PAN_SCALE 0x45f
static const uint8_t PAN_SCALE_LOAD[] = {0xF3, 0x0F, 0x10, 0x15};
static const float *pan_scale; /* k, or NULL if not found: then no outline cut */

/* The camera object (docs/camera-code.md). The eye-from-point call's third
 * argument is camera + CAM_FORWARD. */
#define CAM_EYE 0x00
#define CAM_EYE_START 0x20 /* eye at the start of a move */
#define CAM_UP 0x60
#define CAM_UP_START 0x80     /* up at the start of a mode 4 move */
#define CAM_TARGET_START 0xb0 /* target at the start of a move */
#define CAM_PAN_X 0x114       /* mode 4: the shift, screen x (pixels / zoom) */
#define CAM_PAN_Y 0x118       /* mode 4: the shift, screen y, down */
#define CAM_MODE 0x18d
#define CAM_FORWARD 0x1a0
#define MODE_PAN 4

/* Damping of the least-squares solve: a push at most 1 / (2 sqrt(DAMPING)) =
 * 5 times the game's. Where the plane faces the view the solve is exact to
 * about 1%. */
#define DAMPING 0.01f

typedef float *(*eye_from_point_fn)(float *out, const float *point, const float *forward);
static eye_from_point_fn eye_from_point;

static float dot3(const float *a, const float *b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/* v turned by the rotation yaw.c gives the camera (yaw_camera_rotation). */
static void rotate(float *out, const float m[9], const float *v)
{
    for (int i = 0; i < 3; i++)
        out[i] = m[i * 3] * v[0] + m[i * 3 + 1] * v[1] + m[i * 3 + 2] * v[2];
}

/* The push that moves the target, inside the plane square to f, the way
 * `push` was meant to move it on screen, for a view turned by the rotation m
 * (the yaw, and since ticket 65 the tilt before it).
 *
 * Turned about the target (on_ground 0), the view moves with the target, and
 * the turned screen sees the plane foreshortened: a damped least-squares
 * solve. Turned about the ground point on the stock line of sight through the
 * target (on_ground 1, ticket 37), the view moves with that point, which a
 * push slides along the line of sight onto the ground: a push p moves it by
 * p - (p.y / f.y) f. The ground is seen at the same slant from every side, so
 * that solve is exact at every angle. */
static int turned_push(float out[3], const float push[3], const float *forward, const float *up, const float m[9],
                       int on_ground)
{
    float f[3], u[3], r[3];
    float n = sqrtf(dot3(forward, forward));
    if (n < 1e-6f)
        return 0;
    for (int i = 0; i < 3; i++)
        f[i] = forward[i] / n;
    /* The stock screen axes: up made square to f, and right. */
    float fu = dot3(f, up);
    for (int i = 0; i < 3; i++)
        u[i] = up[i] - fu * f[i];
    n = sqrtf(dot3(u, u));
    if (n < 1e-6f)
        return 0;
    for (int i = 0; i < 3; i++)
        u[i] /= n;
    r[0] = f[1] * u[2] - f[2] * u[1];
    r[1] = f[2] * u[0] - f[0] * u[2];
    r[2] = f[0] * u[1] - f[1] * u[0];

    /* The shift the game meant, in screen axes (the sign of r cancels out). */
    float sx = dot3(push, r), sy = dot3(push, u);
    /* The turned screen's axes, and what a push along r or u does on it. */
    float rt[3], ut[3];
    rotate(rt, m, r);
    rotate(ut, m, u);
    float x1, x2;
    if (on_ground && f[1] < -0.1f) {
        float gr[3], gu[3];
        for (int i = 0; i < 3; i++) {
            gr[i] = r[i] - r[1] / f[1] * f[i];
            gu[i] = u[i] - u[1] / f[1] * f[i];
        }
        float a11 = dot3(rt, gr), a12 = dot3(rt, gu), a21 = dot3(ut, gr), a22 = dot3(ut, gu);
        float det = a11 * a22 - a12 * a21; /* sin(view tilt) / -f.y: 1 untilted in the Default View */
        if (fabsf(det) < 1e-3f)
            return 0;
        x1 = (a22 * sx - a12 * sy) / det;
        x2 = (a11 * sy - a21 * sx) / det;
    } else {
        float a11 = dot3(rt, r), a12 = dot3(rt, u), a21 = dot3(ut, r), a22 = dot3(ut, u);
        /* x = (A^T A + DAMPING I)^-1 A^T s */
        float b1 = a11 * sx + a21 * sy, b2 = a12 * sx + a22 * sy;
        float m11 = a11 * a11 + a21 * a21 + DAMPING, m12 = a11 * a12 + a21 * a22,
              m22 = a12 * a12 + a22 * a22 + DAMPING;
        float det = m11 * m22 - m12 * m12; /* >= DAMPING^2 */
        x1 = (m22 * b1 - m12 * b2) / det;
        x2 = (m11 * b2 - m12 * b1) / det;
    }
    for (int i = 0; i < 3; i++)
        out[i] = r[i] * x1 + u[i] * x2;
    return 1;
}

static float *eye_from_point_hook(float *out, const float *point, const float *forward)
{
    const uint8_t *cam = (const uint8_t *)forward - CAM_FORWARD;
    float m[9];
    if (!yaw_camera_rotation(cam, m))
        return eye_from_point(out, point, forward);
    const float *eye = (const float *)(cam + CAM_EYE), *up = (const float *)(cam + CAM_UP);
    float push[3] = {point[0] - eye[0], point[1] - eye[1], point[2] - eye[2]}, fixed[3];
    if (!turned_push(fixed, push, forward, up, m, 0))
        return eye_from_point(out, point, forward);

    static int logged;
    if (!logged) {
        logged = 1;
        log_line("keep view: first push corrected at %.0f degrees, tilted %.1f more: (%.3f, %.3f, %.3f) -> "
                 "(%.3f, %.3f, %.3f)",
                 (double)yaw_camera_turn(cam), (double)yaw_camera_tilt(cam), (double)push[0], (double)push[1],
                 (double)push[2], (double)fixed[0], (double)fixed[1], (double)fixed[2]);
    }
    _Alignas(16) float moved[4] = {eye[0] + fixed[0], eye[1] + fixed[1], eye[2] + fixed[2], point[3]};
    return eye_from_point(out, moved, forward);
}

/* The cursor move's placing of the camera (ticket 41): from lea r8,[battle
 * camera] (disp32 at +3) through push + eye, the view index, eye from view
 * (call at +0x2b) and the chase (call at +0x4a). Unique in .text (analysis
 * copy: 0x35f379). */
static const char CURSOR_EYE_CALL_PATTERN[] =
    "4C 8D 05 ?? ?? ?? ?? 48 8D 55 97 48 8D 4D 97 E8 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? "
    "44 8B C0 48 8D 55 97 48 8D 4D F7 E8 ?? ?? ?? ?? 0F 28 05 ?? ?? ?? ?? 4C 8D 45 E7 48 8D 55 F7 "
    "0F 29 45 E7 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 0F B7 0F";
#define CURSOR_EYE_CAMERA_LEA 0x00
#define CURSOR_EYE_CALL 0x2b

typedef float *(*eye_from_view_fn)(float *out, const float *point, int view);
static eye_from_view_fn eye_from_view;
static const uint8_t *cursor_camera;

/* The cursor move hands eye from view the eye plus the push along the stock
 * right and up that would bring the cursor's cell back inside the margins of
 * the stock screen. We hand it the eye plus the push that does so on the
 * turned screen. With no shift the push is 0 either way. */
static float *cursor_eye_hook(float *out, const float *point, int view)
{
    const uint8_t *cam = cursor_camera;
    float m[9];
    if (!yaw_camera_rotation(cam, m))
        return eye_from_view(out, point, view);
    const float *eye = (const float *)(cam + CAM_EYE), *up = (const float *)(cam + CAM_UP);
    const float *forward = (const float *)(cam + CAM_FORWARD);
    float push[3] = {point[0] - eye[0], point[1] - eye[1], point[2] - eye[2]}, fixed[3];
    if (dot3(push, push) < 1e-10f || !turned_push(fixed, push, forward, up, m, 0))
        return eye_from_view(out, point, view);

    static int logged;
    if (logged < 40) {
        logged++;
        log_line("keep view: cursor following at %.0f degrees, tilted %.1f more: push (%.3f, %.3f, %.3f) -> "
                 "(%.3f, %.3f, %.3f)%s",
                 (double)yaw_camera_turn(cam), (double)yaw_camera_tilt(cam), (double)push[0], (double)push[1],
                 (double)push[2], (double)fixed[0], (double)fixed[1], (double)fixed[2],
                 logged == 40 ? "; no more of these lines" : "");
    }
    _Alignas(16) float moved[4] = {eye[0] + fixed[0], eye[1] + fixed[1], eye[2] + fixed[2], point[3]};
    return eye_from_view(out, moved, view);
}

static int install_cursor(uint8_t *exe_base, code_range text)
{
    uint8_t *hit;
    int n = scan(text, CURSOR_EYE_CALL_PATTERN, &hit);
    if (n != 1) {
        log_line("keep view: cursor following pattern: %d matches; the cursor following is stock", n);
        return 0;
    }
    uint8_t *call = hit + CURSOR_EYE_CALL;
    cursor_camera = hook_rip_target(hit + CURSOR_EYE_CAMERA_LEA, 3, 7);
    eye_from_view = (eye_from_view_fn)hook_rel32_target(call);
    uint8_t *tramp = hook_alloc_near(call);
    if (!tramp) {
        log_line("keep view: no memory near the exe for the jump; the cursor following is stock");
        return 0;
    }
    hook_write_jmp_abs(tramp, (const void *)cursor_eye_hook);
    int64_t rel = (int64_t)(tramp - (call + 5));
    int32_t rel32 = (int32_t)rel;
    if (rel != rel32 || !hook_patch(call + 1, &rel32, 4)) {
        log_line("keep view: could not redirect the cursor move's eye-from-view call; the cursor following is stock");
        return 0;
    }
    log_line("keep view: the cursor move's eye-from-view call at RVA %#llx (analysis copy: 0x35f3a4) hooked; "
             "eye from view RVA %#llx (0x290e20), camera RVA %#llx (0xce1c30)",
             (unsigned long long)(call - exe_base), (unsigned long long)((uint8_t *)eye_from_view - exe_base),
             (unsigned long long)(cursor_camera - exe_base));
    return 1;
}

/* The view step's clamp (ticket 43).
 *
 * A view step (ChangeView, 0x3988e0 in the analysis copy) works out the new
 * view's target so the cursor keeps its place on screen, measured through View
 * build, so on the turned screen: right on a turned view. Then, for the
 * Bird's-eye Views only, it keeps the screen over the map: 0x3993a0 sets the
 * camera up for the new view on that target, builds its view, projects four
 * fixed corners of the map's box (0x2dc300) and returns how far the middle of
 * the screen is outside the box's margins, and ChangeView moves the target by
 * that along the stock world axes. Turned, both go wrong, as the pan's clamp
 * did (ticket 22): the fixed corners aren't the outermost (at 90 and 180
 * degrees the box came out inside out) and the move points sideways or back
 * on screen. A step from Denam at 180 degrees put the target 23 cells off the
 * map.
 *
 * A view turned by a turn R about the target T sees the map as the stock view
 * sees the map turned back about T. So during 0x3993a0 we have View build
 * build the stock view and hand the clamp the box around the map's eight
 * corners turned back by R about T: its four fixed corners are the outermost
 * again, and its measure is the turned view's. The stock-axis move s it then
 * works out is a move on that stock screen; the move that does the same on
 * the turned screen is R s, which we make where ChangeView copies the moved
 * target back (0x398c5c). The new view turns about its target (a game move
 * puts the pivot back on the target, ground.c), as the clamp assumes. With no
 * turn, or in the Default View (no clamp), everything goes through untouched.
 */

/* ChangeView from building the clamp's inputs to its call to the clamp
 * (0x3993a0, call at +0x51), analysis copy 0x398b48. Unique in .text. */
static const char STEP_CLAMP_CALL_PATTERN[] =
    "4C 8D 45 A0 48 8D 55 80 48 8D 4D 50 E8 ?? ?? ?? ?? 4C 8D 44 24 70 48 8D 55 50 48 8D 4C 24 40 E8 ?? ?? ?? ?? "
    "49 8D 9E 90 00 00 00 48 8B CB 48 8D 54 24 40 E8 ?? ?? ?? ?? 48 8D 44 24 40 48 8B D3 4C 8D 4C 24 30 48 89 44 "
    "24 20 4C 8D 45 50 41 8B CF E8 ?? ?? ?? ?? 48 8B D3 48 8D 4C 24 50 E8 ?? ?? ?? ?? F3 0F 10 4C 24 30 44 0F 2F "
    "C1 F3 0F 10 15 ?? ?? ?? ?? 77 13 F3 0F 10 45 54";
#define STEP_CLAMP_CALL 0x51
/* The first vector copy in the pattern (call at +0x33), and the one that
 * copies the moved target back (lea rdx,[rsp+0x50]; mov rcx,rbx; call), at
 * +0x10c. */
#define STEP_FIRST_COPY_CALL 0x33
#define STEP_COPY_BACK 0x10c
static const uint8_t STEP_COPY_BACK_BYTES[] = {0x48, 0x8D, 0x54, 0x24, 0x50, 0x48, 0x8B, 0xCB, 0xE8};

/* The clamp's call for the map's box (0x2dc300, call at +0x1b), analysis copy
 * 0x3994b2. Unique in .text. */
static const char STEP_BOX_CALL_PATTERN[] = "48 8D 15 ?? ?? ?? ?? 48 8D 4C 24 50 E8 ?? ?? ?? ?? 48 8D 54 24 50 48 8D 4C "
                                            "24 40 E8 ?? ?? ?? ?? F3 0F 10 44 24 40 4C 8D 44 24 20";
#define STEP_BOX_CALL 0x1b

#define VIEW_DEFAULT 0
#define CAM_TARGET 0x90
#define CAM_TARGET_OFFSET 0xc0

typedef void (*step_clamp_fn)(int view, float *target, float *box, float *x, float *y);
typedef void (*map_box_fn)(float *min, float *max);
typedef float *(*copy4_fn)(float *dst, const float *src);
static step_clamp_fn step_clamp;
static map_box_fn map_box;
static copy4_fn copy4;
static int in_step_clamp;
static float step_turn; /* the turn the clamp measured for, until the target is copied back */

static void step_clamp_hook(int view, float *target, float *box, float *x, float *y)
{
    step_turn = 0.0f;
    if (view == VIEW_DEFAULT || !yaw_battle_camera()) { /* ChangeView clamps the Bird's-eye Views only */
        step_clamp(view, target, box, x, y);
        return;
    }
    in_step_clamp = 1;
    yaw_hold_stock(1);
    step_clamp(view, target, box, x, y);
    yaw_hold_stock(0);
    in_step_clamp = 0;
}

/* The map's box, for the clamp only: on a turned view, the box around its
 * corners turned back about the target the clamp set the camera on. */
static void step_box_hook(float *min, float *max)
{
    map_box(min, max);
    if (!in_step_clamp)
        return;
    const uint8_t *cam = yaw_battle_camera();
    float turn = yaw_camera_turn(cam);
    step_turn = turn;
    if (turn == 0.0f)
        return;
    const float *t = (const float *)(cam + CAM_TARGET), *to = (const float *)(cam + CAM_TARGET_OFFSET);
    float px = t[0] + to[0], pz = t[2] + to[2];
    float a = -turn * (3.14159265358979f / 180.0f), c = cosf(a), s = sinf(a);
    float lo[2] = {INFINITY, INFINITY}, hi[2] = {-INFINITY, -INFINITY};
    for (int i = 0; i < 4; i++) {
        float dx = (i & 1 ? max : min)[0] - px, dz = (i & 2 ? max : min)[2] - pz;
        float rx = px + dx * c + dz * s, rz = pz - dx * s + dz * c;
        lo[0] = fminf(lo[0], rx), hi[0] = fmaxf(hi[0], rx);
        lo[1] = fminf(lo[1], rz), hi[1] = fmaxf(hi[1], rz);
    }
    min[0] = lo[0], min[2] = lo[1];
    max[0] = hi[0], max[2] = hi[1];
}

/* ChangeView copies the target its clamp moved (src) back over the one it
 * moved from (dst). On a turned view the move was worked out on the stock
 * screen: turn it by the view's turn. */
static float *step_copy_hook(float *dst, const float *src)
{
    float turn = step_turn;
    step_turn = 0.0f;
    float dx = src[0] - dst[0], dz = src[2] - dst[2];
    if (turn == 0.0f || dx * dx + dz * dz < 1e-12f)
        return copy4(dst, src);
    float a = turn * (3.14159265358979f / 180.0f), c = cosf(a), s = sinf(a);
    float mx = dx * c + dz * s, mz = -dx * s + dz * c;
    static int logged;
    if (logged < 40) {
        logged++;
        log_line("keep view: view step's clamp at %.0f degrees: target (%.3f, %.3f, %.3f), move (%.3f, %.3f) -> "
                 "(%.3f, %.3f)%s",
                 (double)turn, (double)dst[0], (double)dst[1], (double)dst[2], (double)dx, (double)dz, (double)mx,
                 (double)mz, logged == 40 ? "; no more of these lines" : "");
    }
    _Alignas(16) float moved[4] = {dst[0] + mx, src[1], dst[2] + mz, src[3]};
    return copy4(dst, moved);
}

/* Redirects the call rel32 at call to hook through a page near the exe; the
 * call's old target in *old. */
static int redirect_call(uint8_t *call, const void *hook, void **old)
{
    if (call[0] != 0xE8)
        return 0;
    uint8_t *tramp = hook_alloc_near(call);
    if (!tramp)
        return 0;
    *old = hook_rel32_target(call);
    hook_write_jmp_abs(tramp, hook);
    int64_t rel = (int64_t)(tramp - (call + 5));
    int32_t rel32 = (int32_t)rel;
    return rel == rel32 && hook_patch(call + 1, &rel32, 4);
}

static int install_step(uint8_t *exe_base, code_range text)
{
    uint8_t *hit, *box_hit;
    int n = scan(text, STEP_CLAMP_CALL_PATTERN, &hit), nb = scan(text, STEP_BOX_CALL_PATTERN, &box_hit);
    if (n != 1 || nb != 1) {
        log_line("keep view: view step clamp pattern: %d matches, its box call %d; view steps are stock", n, nb);
        return 0;
    }
    uint8_t *copy_back = hit + STEP_COPY_BACK;
    if (memcmp(copy_back, STEP_COPY_BACK_BYTES, sizeof STEP_COPY_BACK_BYTES) != 0 ||
        hook_rel32_target(copy_back + 8) != hook_rel32_target(hit + STEP_FIRST_COPY_CALL)) {
        log_line("keep view: ChangeView's copy of the clamped target isn't at +%#x; view steps are stock",
                 STEP_COPY_BACK);
        return 0;
    }
    void *old;
    /* The copy first: until the other two are in, it only copies. */
    if (!redirect_call(copy_back + 8, (const void *)step_copy_hook, &old)) {
        log_line("keep view: could not redirect ChangeView's copy; view steps are stock");
        return 0;
    }
    copy4 = (copy4_fn)old;
    if (!redirect_call(box_hit + STEP_BOX_CALL, (const void *)step_box_hook, &old)) {
        log_line("keep view: could not redirect the clamp's box call; view steps are stock");
        return 0;
    }
    map_box = (map_box_fn)old;
    if (!redirect_call(hit + STEP_CLAMP_CALL, (const void *)step_clamp_hook, &old)) {
        log_line("keep view: could not redirect ChangeView's clamp call; view steps are stock");
        return 0;
    }
    step_clamp = (step_clamp_fn)old;
    log_line("keep view: view step clamp call at RVA %#llx (analysis copy: 0x398b99), its box call at RVA %#llx "
             "(0x3994cd) and the copy back at RVA %#llx (0x398c5c) hooked",
             (unsigned long long)(hit + STEP_CLAMP_CALL - exe_base),
             (unsigned long long)(box_hit + STEP_BOX_CALL - exe_base),
             (unsigned long long)(copy_back + 8 - exe_base));
    return 1;
}

typedef void (*camera_update_fn)(uint8_t *cam, float t);
static camera_update_fn camera_update;

/* Mode 4 moves the eye by (R * x - U * y) * k from where the move started,
 * with U the up then and R = normalize(D x U), D the direction from that eye
 * to that target. We hand it the x and y that make that the push which shifts
 * the turned screen by (x, y). */
/* Analysis (ticket 47): with TORFC_TRACE_PAN set in the game's environment,
 * each pan frame logs the clamped shift, the target, the stock forward, the
 * pivot and the box on screen the clamp measured. */
static int trace_pan;
static long trace_lines;
static float trace_box[4];

static void trace_pan_frame(const uint8_t *cam)
{
    if (!trace_pan || trace_lines > 20000)
        return;
    trace_lines++;
    const float *t = (const float *)(cam + CAM_TARGET), *to = (const float *)(cam + CAM_TARGET_OFFSET);
    const float *f = (const float *)(cam + CAM_FORWARD);
    float g[3] = {0, 0, 0};
    int st = yaw_ground_pivot(cam, g);
    log_line("pan: turn %.1f tilt %.1f shift %.3f %.3f target %.3f %.3f %.3f f %.4f %.4f %.4f pivot %d %.3f %.3f "
             "%.3f box %.1f %.1f %.1f %.1f",
             (double)yaw_camera_turn(cam), (double)yaw_camera_tilt(cam), (double)*(const float *)(cam + CAM_PAN_X),
             (double)*(const float *)(cam + CAM_PAN_Y), (double)(t[0] + to[0]), (double)(t[1] + to[1]),
             (double)(t[2] + to[2]), (double)f[0], (double)f[1], (double)f[2], st, (double)g[0], (double)g[1],
             (double)g[2], (double)trace_box[0], (double)trace_box[1], (double)trace_box[2], (double)trace_box[3]);
    static int map_logged;
    if (!map_logged && map_box) {
        _Alignas(16) float lo[4], hi[4];
        map_box(lo, hi);
        map_logged = 1;
        log_line("pan: map box %.3f %.3f %.3f .. %.3f %.3f %.3f", (double)lo[0], (double)lo[1], (double)lo[2],
                 (double)hi[0], (double)hi[1], (double)hi[2]);
    }
}

/* The map's outline on screen (ticket 68).
 *
 * The game's clamp keeps the middle of the screen inside the rectangle around
 * the map on screen (ticket 47). At 0 degrees that rectangle's top is the
 * castle, at the far corner; at a turned view whatever stands at the screen's
 * sides sets it, and a long pan up at 135 or 315 degrees ended with only
 * backdrop on screen, the middle's line of sight 9 units past the far edge.
 * On a turned or tilted view the pan's limit is the map's own outline on
 * screen instead: after the game's clamp, the shift is cut so the middle's
 * line of sight still meets the map (the game's mesh and the new faces a
 * turned view draws). A pan so stops with the map's edge in the middle of the
 * screen, and slides along that edge when pushed across it.
 *
 * The middle's line of sight is the line through the pivot along the turned
 * forward (yaw.c turns eye and target about a pivot on the stock line of
 * sight). Whether a line meets a triangle is a question in the plane square
 * to it, so the map is projected onto that plane (axes: the turned screen's
 * right and up) and the middle is a point there. A shift moves the pivot by
 * the push mode 4 makes (turned_push), along the ground at a ground pivot:
 * linear in the shift.
 *   - If the middle ends over the map, the shift is the game's.
 *   - If it was over the map and the shift takes it off, it goes to the
 *     nearest point of the outline instead (at most twice the shift away).
 *   - If it was already off the map (the game's own moves can leave it so),
 *     a shift may bring it closer or keep its distance, sliding round the
 *     outline, but not take it further off.
 * With no map, or a view the mod doesn't turn, the game's shift stands. */
#define OUTLINE_ON 0.02f /* world units: this close counts as over the map */

static float (*outline_pts)[2];
static int outline_cap;
static int outline_trace_count;
static int outline_held; /* the last pan frame was cut; a frame without a pan ends the hold (for the log) */

/* The map's vertices projected on the plane with axes a and b, into
 * outline_pts; their number (whole triangles), 0 with no map. */
static int outline_project(const float a[3], const float b[3])
{
    int count, fcount = 0;
    uint32_t sum;
    const hs_vertex *v = hidden_sides_map_mesh(&count, &sum);
    if (!v || count < 3)
        return 0;
    const hs_vertex *f = hidden_sides_turned_faces(&fcount);
    if (!f || fcount < 0)
        fcount = 0;
    count -= count % 3, fcount -= fcount % 3;
    int total = count + fcount;
    if (total > outline_cap) {
        void *grown = realloc(outline_pts, (size_t)total * sizeof *outline_pts);
        if (!grown)
            return 0;
        outline_pts = grown, outline_cap = total;
    }
    for (int i = 0; i < total; i++) {
        const float *pos = i < count ? v[i].pos : f[i - count].pos;
        outline_pts[i][0] = dot3(pos, a);
        outline_pts[i][1] = dot3(pos, b);
    }
    return total;
}

static float cross2(const float *o, const float *e, const float *p)
{
    return (e[0] - o[0]) * (p[1] - o[1]) - (e[1] - o[1]) * (p[0] - o[0]);
}

/* How far p lies from the map projected (n vertices of outline_pts): 0 over
 * it. The nearest point of the map in q. */
static float outline_distance(int n, const float p[2], float q[2])
{
    float best = INFINITY;
    q[0] = p[0], q[1] = p[1];
    for (int i = 0; i + 2 < n; i += 3) {
        const float *A = outline_pts[i], *B = outline_pts[i + 1], *C = outline_pts[i + 2];
        float x0 = fminf(fminf(A[0], B[0]), C[0]), x1 = fmaxf(fmaxf(A[0], B[0]), C[0]);
        float y0 = fminf(fminf(A[1], B[1]), C[1]), y1 = fmaxf(fmaxf(A[1], B[1]), C[1]);
        float bx = fmaxf(fmaxf(x0 - p[0], p[0] - x1), 0.0f), by = fmaxf(fmaxf(y0 - p[1], p[1] - y1), 0.0f);
        if (bx * bx + by * by >= best * best)
            continue;
        if (fabsf(cross2(A, B, C)) > 1e-6f) { /* seen edge-on, only its edges count */
            float d1 = cross2(A, B, p), d2 = cross2(B, C, p), d3 = cross2(C, A, p);
            if ((d1 >= 0.0f && d2 >= 0.0f && d3 >= 0.0f) || (d1 <= 0.0f && d2 <= 0.0f && d3 <= 0.0f)) {
                q[0] = p[0], q[1] = p[1];
                return 0.0f;
            }
        }
        const float *e[3][2] = {{A, B}, {B, C}, {C, A}};
        for (int k = 0; k < 3; k++) {
            const float *s0 = e[k][0], *s1 = e[k][1];
            float ex = s1[0] - s0[0], ey = s1[1] - s0[1], ee = ex * ex + ey * ey;
            float u = ee > 0.0f ? ((p[0] - s0[0]) * ex + (p[1] - s0[1]) * ey) / ee : 0.0f;
            u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
            float cx = s0[0] + u * ex, cy = s0[1] + u * ey;
            float dd = sqrtf((p[0] - cx) * (p[0] - cx) + (p[1] - cy) * (p[1] - cy));
            if (dd < best)
                best = dd, q[0] = cx, q[1] = cy;
        }
    }
    return best;
}

/* The shift (*x, *y) cut so the middle stays over the map's outline, as
 * above, for the pan mode 4 is about to make: r the stock right (unit), up
 * the stock up then, d the stock line of sight, m the view's rotation, pivot
 * the point it turns about (at a ground pivot, on_ground), scale mode 4's t k
 * (the push turned_push gives is in shift units). Returns 1 if the shift was
 * changed. */
static int outline_cut(const uint8_t *cam, const float m[9], const float r[3], const float *up, const float d[3],
                       int on_ground, const float pivot[3], float scale, float *x, float *y)
{
    int was_held = outline_held;
    outline_held = 0;
    float f[3], u[3], a[3], b[3], fu, n = sqrtf(dot3(d, d));
    if (n < 1e-6f)
        return 0;
    for (int i = 0; i < 3; i++)
        f[i] = d[i] / n;
    fu = dot3(f, up);
    for (int i = 0; i < 3; i++)
        u[i] = up[i] - fu * f[i];
    n = sqrtf(dot3(u, u));
    if (n < 1e-6f)
        return 0;
    for (int i = 0; i < 3; i++)
        u[i] /= n;
    if (!(scale > 0.0f) || !isfinite(scale))
        return 0;
    rotate(a, m, r);
    rotate(b, m, u);
    int count = outline_project(a, b);
    if (count == 0)
        return 0;

    /* Where a unit shift in x and in y takes the middle, in the plane. */
    float e[2][2];
    for (int k = 0; k < 2; k++) {
        float push[3], fixed[3];
        for (int i = 0; i < 3; i++)
            push[i] = k == 0 ? r[i] : -up[i];
        if (!turned_push(fixed, push, d, up, m, on_ground))
            return 0;
        if (on_ground && f[1] < -0.1f) { /* the pivot slides along the line of sight onto its height */
            float s = fixed[1] / f[1];
            for (int i = 0; i < 3; i++)
                fixed[i] -= s * f[i];
        }
        e[k][0] = dot3(fixed, a) * scale;
        e[k][1] = dot3(fixed, b) * scale;
    }
    float c[2] = {dot3(pivot, a), dot3(pivot, b)}, qc[2], q[2];
    float p[2] = {c[0] + *x * e[0][0] + *y * e[1][0], c[1] + *x * e[0][1] + *y * e[1][1]};
    float dc = outline_distance(count, c, qc), dp = outline_distance(count, p, q);
    if (trace_pan && outline_trace_count < 20000) {
        outline_trace_count++;
        log_line("pan: outline: middle %.3f from the map, after the game's shift %.3f", (double)dc, (double)dp);
    }
    if (dp <= fmaxf(dc, OUTLINE_ON))
        return 0;
    float keep = dc > OUTLINE_ON ? dc / dp : 0.0f;
    float to[2] = {q[0] + (p[0] - q[0]) * keep - c[0], q[1] + (p[1] - q[1]) * keep - c[1]};
    float det = e[0][0] * e[1][1] - e[0][1] * e[1][0], nx = 0.0f, ny = 0.0f;
    if (fabsf(det) > 1e-12f) {
        nx = (to[0] * e[1][1] - to[1] * e[1][0]) / det;
        ny = (e[0][0] * to[1] - e[0][1] * to[0]) / det;
    }
    static int logged;
    if (!was_held && logged < 60) {
        logged++;
        log_line("keep view: pan held at the map's outline at %.0f degrees, tilted %.1f more: the middle %.2f from the "
                 "map, the game's shift (%.3f, %.3f) would take it %.2f off: (%.3f, %.3f)%s",
                 (double)yaw_camera_turn(cam), (double)yaw_camera_tilt(cam), (double)dc, (double)*x, (double)*y,
                 (double)dp, (double)nx, (double)ny, logged == 60 ? "; no more of these lines" : "");
    }
    outline_held = 1;
    *x = nx, *y = ny;
    return 1;
}

/* A turn about the cursor (ticket 72, ground.c) slides the middle of the
 * screen round the cursor: the same outline rule as a pan's, in the same
 * plane (square to the turned line of sight, axes the turned screen's right
 * and up), with the middle's move given as a point rather than a shift. The
 * point the cut gives is taken back along the turned line of sight to the
 * pivot's height. */
static int turn_held;

int keep_view_turn_outline(const uint8_t *cam, const float m[9], const float from[3], float to[3])
{
    int was_held = turn_held;
    turn_held = 0;
    const float *fw = (const float *)(cam + CAM_FORWARD), *up = (const float *)(cam + CAM_UP);
    float f[3], u[3], r[3], a[3], b[3], F[3], n = sqrtf(dot3(fw, fw));
    if (n < 1e-6f)
        return 0;
    for (int i = 0; i < 3; i++)
        f[i] = fw[i] / n;
    float fu = dot3(f, up);
    for (int i = 0; i < 3; i++)
        u[i] = up[i] - fu * f[i];
    n = sqrtf(dot3(u, u));
    if (n < 1e-6f)
        return 0;
    for (int i = 0; i < 3; i++)
        u[i] /= n;
    r[0] = f[1] * u[2] - f[2] * u[1];
    r[1] = f[2] * u[0] - f[0] * u[2];
    r[2] = f[0] * u[1] - f[1] * u[0];
    rotate(a, m, r);
    rotate(b, m, u);
    rotate(F, m, f);
    if (fabsf(F[1]) < 1e-3f)
        return 0;
    int count = outline_project(a, b);
    if (count == 0)
        return 0;
    float c[2] = {dot3(from, a), dot3(from, b)}, p[2] = {dot3(to, a), dot3(to, b)}, qc[2], q[2];
    float dc = outline_distance(count, c, qc), dp = outline_distance(count, p, q);
    if (dp <= fmaxf(dc, OUTLINE_ON))
        return 0;
    float keep = dc > OUTLINE_ON ? dc / dp : 0.0f;
    float s = q[0] + (p[0] - q[0]) * keep, t = q[1] + (p[1] - q[1]) * keep, h = to[1];
    float lambda = (h - s * a[1] - t * b[1]) / F[1];
    float cut[3];
    for (int i = 0; i < 3; i++)
        cut[i] = s * a[i] + t * b[i] + lambda * F[i];
    static int logged;
    if (!was_held && logged < 60) {
        logged++;
        log_line("keep view: turn about the cursor held at the map's outline at %.0f degrees, tilted %.1f more: the "
                 "middle %.2f from the map, would go %.2f off: (%.2f, %.2f) -> (%.2f, %.2f)%s",
                 (double)yaw_camera_turn(cam), (double)yaw_camera_tilt(cam), (double)dc, (double)dp, (double)to[0],
                 (double)to[2], (double)cut[0], (double)cut[2], logged == 60 ? "; no more of these lines" : "");
    }
    turn_held = 1;
    memcpy(to, cut, sizeof cut);
    return 1;
}

static void camera_update_hook(uint8_t *cam, float t)
{
    float m[9], ground[3];
    if (cam[CAM_MODE] == MODE_PAN)
        trace_pan_frame(cam);
    if (cam[CAM_MODE] == MODE_PAN)
        ground_note_pan();
    else if (cam == yaw_battle_camera())
        outline_held = 0;
    if (cam[CAM_MODE] != MODE_PAN || !yaw_camera_rotation(cam, m)) {
        camera_update(cam, t);
        return;
    }
    float *px = (float *)(cam + CAM_PAN_X), *py = (float *)(cam + CAM_PAN_Y);
    const float *eye0 = (const float *)(cam + CAM_EYE_START), *target0 = (const float *)(cam + CAM_TARGET_START);
    const float *up = (const float *)(cam + CAM_UP_START);
    float d[3] = {target0[0] - eye0[0], target0[1] - eye0[1], target0[2] - eye0[2]};
    float r[3] = {d[1] * up[2] - d[2] * up[1], d[2] * up[0] - d[0] * up[2], d[0] * up[1] - d[1] * up[0]};
    float rn = sqrtf(dot3(r, r)), uu = dot3(up, up);
    float x = *px, y = *py, push[3], fixed[3];
    if (rn < 1e-6f || uu < 1e-6f) {
        camera_update(cam, t);
        return;
    }
    for (int i = 0; i < 3; i++)
        r[i] /= rn;
    int kind = yaw_ground_pivot(cam, ground);
    if (kind == PIVOT_TARGET) {
        const float *tg = (const float *)(cam + CAM_TARGET), *to = (const float *)(cam + CAM_TARGET_OFFSET);
        for (int i = 0; i < 3; i++)
            ground[i] = tg[i] + to[i];
    }
    if (pan_scale)
        outline_cut(cam, m, r, up, d, kind == PIVOT_GROUND, ground, t * *pan_scale, &x, &y);
    for (int i = 0; i < 3; i++)
        push[i] = r[i] * x - up[i] * y;
    if (!turned_push(fixed, push, d, up, m, kind == PIVOT_GROUND)) {
        camera_update(cam, t);
        return;
    }
    static int logged;
    if (!logged) {
        logged = 1;
        log_line("keep view: first pan turned at %.0f degrees, tilted %.1f more: shift (%.3f, %.3f) -> (%.3f, %.3f)",
                 (double)yaw_camera_turn(cam), (double)yaw_camera_tilt(cam), (double)x, (double)y,
                 (double)dot3(fixed, r), (double)(-dot3(fixed, up) / uu));
    }
    *px = dot3(fixed, r);
    *py = -dot3(fixed, up) / uu;
    camera_update(cam, t);
    static int scale_logged;
    if (pan_scale && scale_logged < 3 && dot3(fixed, fixed) > 1e-10f) { /* the outline's model of mode 4's move */
        scale_logged++;
        const float *eye = (const float *)(cam + CAM_EYE);
        float moved[3] = {eye[0] - eye0[0], eye[1] - eye0[1], eye[2] - eye0[2]};
        log_line("keep view: pan move %.4f along the push, %.4f across it; the outline's model says %.4f (t %.3f, k "
                 "%.4f)",
                 (double)(dot3(moved, fixed) / sqrtf(dot3(fixed, fixed))),
                 (double)sqrtf(fmaxf(dot3(moved, moved) - dot3(moved, fixed) * dot3(moved, fixed) / dot3(fixed, fixed),
                                     0.0f)),
                 (double)(t * *pan_scale * sqrtf(dot3(fixed, fixed))), (double)t, (double)*pan_scale);
    }
    *px = x, *py = y; /* the shift on the turned screen, as the game's own (cut to the map's outline, ticket 68) */
}

/* The map's box on screen (RVA 0x28a740): out = {left, right, top, bottom}
 * in pixels of a 480 x 270 screen, from the box's corners min and max. It
 * projects four fixed corners, the ones that are outermost in the three stock
 * views: left from (min x, min y, max z), top from (min x, max y, min z),
 * right from (max x, min y, min z), bottom from (max x, min y, max z). In a
 * turned view other corners are outermost (at 180 degrees "left" is the
 * rightmost), the box comes out inside out, and the pan's clamp then forces
 * the camera off. Its first 5 bytes (mov [rsp+8],rbx) hold no RIP-relative
 * operand. */
static const char SCREEN_BOX_PATTERN[] = "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 4C 89 74 24 20 55 48 8B EC "
                                         "48 83 EC 60 F3 0F 10 02 48 8D 05 ?? ?? ?? ?? F3 0F 10 4A 04";
#define SCREEN_BOX_STOLEN 5

typedef void (*screen_box_fn)(float *out, const float *min, const float *max, char unzoomed);
static screen_box_fn screen_box;

/* The map's own shape, for the pan's box on a turned view (ticket 47).
 *
 * The box the game hands the clamp is the map's bounding box, and its top is
 * the height of the map's tallest point, at every corner. The stock view's far
 * corner is where a map is built tall (Almorica's castle), so there the box's
 * top is the map's own. A turned view's far corner is the map's low front: the
 * box's top is air there, and a long pan up ended about ten units from any
 * terrain at 180 and 270 degrees, where the stock view's ends six from it.
 *
 * Any linear measure of a vertical column of points is largest at its top or
 * its bottom, so the mesh's columns' highest and lowest vertices (bucketed by
 * x and z) stand for the whole mesh. Built once per mesh. */
#define SHAPE_BUCKETS_PER_CELL 4.0f
#define SHAPE_MAX_BUCKETS 1024 /* along x or z */

static struct {
    const hs_vertex *mesh, *faces;
    int count, faces_count;
    uint32_t sum;
    float (*points)[3];
    int n;
} shape;

/* Vertex i of the mesh (count vertices) followed by the turned view's new
 * faces (ticket 68: the pan's box then holds all the outline the pan keeps
 * the middle of the screen in). */
#define SHAPE_VERTEX(i) ((i) < count ? &v[i] : &f[(i) - count])

static int shape_build(const hs_vertex *v, int count, const hs_vertex *f, int fcount)
{
    int x0 = INT32_MAX, x1 = INT32_MIN, z0 = INT32_MAX, z1 = INT32_MIN, total = count + fcount;
    for (int i = 0; i < total; i++) {
        int x = (int)floorf(SHAPE_VERTEX(i)->pos[0] * SHAPE_BUCKETS_PER_CELL + 0.5f),
            z = (int)floorf(SHAPE_VERTEX(i)->pos[2] * SHAPE_BUCKETS_PER_CELL + 0.5f);
        x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1;
        z0 = z < z0 ? z : z0, z1 = z > z1 ? z : z1;
    }
    if (count <= 0 || x1 - x0 >= SHAPE_MAX_BUCKETS || z1 - z0 >= SHAPE_MAX_BUCKETS)
        return 0;
    int w = x1 - x0 + 1, h = z1 - z0 + 1;
    int *lo = malloc((size_t)w * h * sizeof *lo), *hi = malloc((size_t)w * h * sizeof *hi);
    if (!lo || !hi) {
        free(lo), free(hi);
        return 0;
    }
    memset(lo, 0xff, (size_t)w * h * sizeof *lo);
    memset(hi, 0xff, (size_t)w * h * sizeof *hi);
    int columns = 0;
    for (int i = 0; i < total; i++) {
        const float *pos = SHAPE_VERTEX(i)->pos;
        int x = (int)floorf(pos[0] * SHAPE_BUCKETS_PER_CELL + 0.5f), z = (int)floorf(pos[2] * SHAPE_BUCKETS_PER_CELL + 0.5f);
        int k = (z - z0) * w + (x - x0);
        if (lo[k] < 0)
            columns++, lo[k] = hi[k] = i;
        else if (pos[1] < SHAPE_VERTEX(lo[k])->pos[1])
            lo[k] = i;
        else if (pos[1] > SHAPE_VERTEX(hi[k])->pos[1])
            hi[k] = i;
    }
    shape.points = malloc((size_t)columns * 2 * sizeof *shape.points);
    if (shape.points) {
        for (int k = 0; k < w * h; k++) {
            if (lo[k] < 0)
                continue;
            memcpy(shape.points[shape.n++], SHAPE_VERTEX(lo[k])->pos, sizeof *shape.points);
            if (hi[k] != lo[k])
                memcpy(shape.points[shape.n++], SHAPE_VERTEX(hi[k])->pos, sizeof *shape.points);
        }
    }
    free(lo), free(hi);
    float b0[3] = {INFINITY, INFINITY, INFINITY}, b1[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (int i = 0; i < shape.n; i++)
        for (int j = 0; j < 3; j++)
            b0[j] = fminf(b0[j], shape.points[i][j]), b1[j] = fmaxf(b1[j], shape.points[i][j]);
    log_line("keep view: the map's shape for the pan's box on a turned view: %d points, the tops and feet of %d "
             "columns of its %d vertices and %d of the turned view's new faces, from (%.2f, %.2f, %.2f) to (%.2f, "
             "%.2f, %.2f)",
             shape.n, columns, count, fcount, (double)b0[0], (double)b0[1], (double)b0[2], (double)b1[0],
             (double)b1[1], (double)b1[2]);
    return shape.n;
}
#undef SHAPE_VERTEX

/* The box on screen around the map's own shape, or 0 with no map. */
static int shape_on_screen(float box[4], char unzoomed)
{
    int count;
    uint32_t sum;
    const hs_vertex *v = hidden_sides_map_mesh(&count, &sum);
    if (!v)
        return 0;
    int fcount = 0;
    const hs_vertex *f = hidden_sides_turned_faces(&fcount);
    if (!f)
        fcount = 0;
    if (v != shape.mesh || count != shape.count || sum != shape.sum || f != shape.faces || fcount != shape.faces_count) {
        free(shape.points);
        memset(&shape, 0, sizeof shape);
        shape.mesh = v, shape.count = count, shape.sum = sum, shape.faces = f, shape.faces_count = fcount;
        shape_build(v, count, f, fcount);
    }
    if (shape.n == 0)
        return 0;
    box[0] = box[2] = INFINITY;
    box[1] = box[3] = -INFINITY;
    for (int i = 0; i < shape.n; i++) {
        _Alignas(16) float c[4] = {shape.points[i][0], shape.points[i][1], shape.points[i][2], 1.0f};
        float s[4];
        screen_box(s, c, c, unzoomed);
        box[0] = fminf(box[0], s[0]);
        box[1] = fmaxf(box[1], s[0]);
        box[2] = fminf(box[2], s[2]);
        box[3] = fmaxf(box[3], s[2]);
    }
    return 1;
}

/* With the view turned or tilted (ticket 65): the box around all eight
 * corners, each projected by the game's own function (given the corner as
 * both min and max, it returns that corner's x twice and y twice), cut down
 * to the box around the map's own shape (ticket 47). */
static void screen_box_hook(float *out, const float *min, const float *max, char unzoomed)
{
    if (yaw_view_degrees() == 0.0f && yaw_view_tilt() == 0.0f) {
        screen_box(out, min, max, unzoomed);
        memcpy(trace_box, out, sizeof trace_box);
        return;
    }
    float box[4] = {INFINITY, -INFINITY, INFINITY, -INFINITY}, own[4];
    for (int i = 0; i < 8; i++) {
        _Alignas(16) float c[4] = {(i & 1 ? max : min)[0], (i & 2 ? max : min)[1], (i & 4 ? max : min)[2], 1.0f};
        float s[4];
        screen_box(s, c, c, unzoomed);
        box[0] = fminf(box[0], s[0]);
        box[1] = fmaxf(box[1], s[0]);
        box[2] = fminf(box[2], s[2]);
        box[3] = fmaxf(box[3], s[2]);
    }
    if (shape_on_screen(own, unzoomed) && own[0] < own[1] && own[2] < own[3]) {
        box[0] = fmaxf(box[0], own[0]);
        box[1] = fminf(box[1], own[1]);
        box[2] = fmaxf(box[2], own[2]);
        box[3] = fminf(box[3], own[3]);
    }
    memcpy(out, box, sizeof box);
    memcpy(trace_box, box, sizeof box);
}

static int install_pan(uint8_t *exe_base, code_range text)
{
    uint8_t *entry, *box;
    const char *why;
    int n = scan(text, CAMERA_UPDATE_PATTERN, &entry), nb = scan(text, SCREEN_BOX_PATTERN, &box);
    if (n != 1 || nb != 1) {
        log_line("keep view: camera update pattern: %d matches, screen box pattern %d; the left stick pans as stock",
                 n, nb);
        return 0;
    }
    void *gb = hook_entry(box, SCREEN_BOX_STOLEN, (const void *)screen_box_hook, &why);
    if (!gb) {
        log_line("keep view: screen box: %s; the left stick pans as stock", why);
        return 0;
    }
    screen_box = (screen_box_fn)gb;
    void *g = hook_entry(entry, CAMERA_UPDATE_STOLEN, (const void *)camera_update_hook, &why);
    if (!g) {
        log_line("keep view: camera update: %s; the left stick pans as stock", why);
        return 0;
    }
    camera_update = (camera_update_fn)g;
    trace_pan = GetEnvironmentVariableW(L"TORFC_TRACE_PAN", NULL, 0) != 0;
    if (memcmp(entry + CAMERA_UPDATE_PAN_SCALE, PAN_SCALE_LOAD, sizeof PAN_SCALE_LOAD) == 0) {
        pan_scale = (const float *)hook_rip_target(entry + CAMERA_UPDATE_PAN_SCALE, 4, 8);
        log_line("keep view: mode 4's scale at RVA %#llx (analysis copy: 0xce4990); a turned view's pan stops at the "
                 "map's outline",
                 (unsigned long long)((const uint8_t *)pan_scale - exe_base));
    } else {
        log_line("keep view: mode 4's scale isn't at +%#x; a turned view's pan stops at the map's box as before",
                 CAMERA_UPDATE_PAN_SCALE);
    }
    log_line("keep view: camera update at RVA %#llx (analysis copy: 0x2914a0) and screen box at RVA %#llx "
             "(0x28a740) hooked",
             (unsigned long long)(entry - exe_base), (unsigned long long)(box - exe_base));
    return 1;
}

static int install_keep_point(uint8_t *exe_base, code_range text)
{
    uint8_t *hit;
    int n = scan(text, EYE_FROM_POINT_CALL_PATTERN, &hit);
    if (n != 1) {
        log_line("keep view: keep-on-screen pattern: %d matches; keeping a point on screen is stock", n);
        return 0;
    }
    uint8_t *call = hit + EYE_FROM_POINT_CALL;
    eye_from_point = (eye_from_point_fn)hook_rel32_target(call);

    uint8_t *tramp = hook_alloc_near(call);
    if (!tramp) {
        log_line("keep view: no memory near the exe for the jump; keeping a point on screen is stock");
        return 0;
    }
    hook_write_jmp_abs(tramp, (const void *)eye_from_point_hook);
    int64_t rel = (int64_t)(tramp - (call + 5));
    int32_t rel32 = (int32_t)rel;
    if (rel != rel32 || !hook_patch(call + 1, &rel32, 4)) {
        log_line("keep view: could not redirect the eye-from-point call; keeping a point on screen is stock");
        return 0;
    }
    log_line("keep view: keep-on-screen's eye-from-point call at RVA %#llx (analysis copy: 0x3a3a31) hooked; "
             "eye from point RVA %#llx (0x290dc0)",
             (unsigned long long)(call - exe_base), (unsigned long long)((uint8_t *)eye_from_point - exe_base));
    return 1;
}

int keep_view_install(uint8_t *exe_base, code_range text)
{
    /* All four or the part is off (ticket 84): without any one of them a
     * turned view's camera moves the wrong way on screen, and where the game
     * corrects the move it runs off the map. Each is tried, so the log names
     * every one that is off. */
    int pan = install_pan(exe_base, text);
    int cursor = install_cursor(exe_base, text);
    int step = install_step(exe_base, text);
    int keep = install_keep_point(exe_base, text);
    return pan && cursor && step && keep;
}
