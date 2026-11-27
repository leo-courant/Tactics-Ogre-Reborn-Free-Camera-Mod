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
 * array through the frame camera function's lea, and turn only that camera.
 *
 * Unit sprites pick their facing frame without looking at the camera, so the
 * hook also has facing.c turn them by the nearest quarter turn (ADR 0004).
 * Units are drawn with an offset the game derives partly from the frame's
 * view, so on the frame camera's own call the hook tells placement.c how far
 * that view is turned (ticket 15).
 *
 * v0 controls are debug keys, read with GetAsyncKeyState each time View build
 * runs for the battle camera (several times a frame): ] adds 15 degrees,
 * [ takes 15 away, \ is Reset Camera. Ticket 08 replaces them.
 */

#include <math.h>
#include <string.h>
#include <windows.h>

#include "facing.h"
#include "hook.h"
#include "log.h"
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

#define STEP_DEGREES 15.0f

static void set_yaw(float degrees)
{
    degrees = fmodf(degrees, 360.0f);
    if (degrees < 0.0f)
        degrees += 360.0f;
    if (degrees > 359.99f || degrees < 0.01f)
        degrees = 0.0f;
    yaw.degrees = degrees;
    log_line("yaw offset: %.0f degrees", (double)degrees);
}

static int pressed(int vk, int *was_down)
{
    int down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    int edge = down && !*was_down;
    *was_down = down;
    return edge;
}

static void poll_keys(void)
{
    static int add_down, sub_down, reset_down;
    if (pressed(VK_OEM_6, &add_down)) /* ] */
        set_yaw(yaw.degrees + STEP_DEGREES);
    if (pressed(VK_OEM_4, &sub_down)) /* [ */
        set_yaw(yaw.degrees - STEP_DEGREES);
    if (pressed(VK_OEM_5, &reset_down)) /* \ : Reset Camera */
        set_yaw(0.0f);
}

/* Turn v about the vertical axis: the same sense as tools/memscan/turn.py. */
static void turn_vec(float *v, float c, float s)
{
    float x = v[0], z = v[2];
    v[0] = x * c + z * s;
    v[2] = -x * s + z * c;
}

/* A turned copy of the camera: the eye goes round the vertical axis through
 * the look-at target, and up and forward turn with it. The effective eye and
 * target are the stored ones plus their offsets, as View build adds them. */
static void turn_camera(uint8_t *cam, float degrees)
{
    float a = degrees * (3.14159265358979f / 180.0f), c = cosf(a), s = sinf(a);
    float *eye = (float *)(cam + CAM_EYE), *eye_off = (float *)(cam + CAM_EYE_OFFSET);
    const float *target = (const float *)(cam + CAM_TARGET), *target_off = (const float *)(cam + CAM_TARGET_OFFSET);
    float pivot[3], rel[3];
    for (int i = 0; i < 3; i++) {
        pivot[i] = target[i] + target_off[i];
        rel[i] = eye[i] + eye_off[i] - pivot[i];
    }
    turn_vec(rel, c, s);
    for (int i = 0; i < 3; i++)
        eye[i] = pivot[i] + rel[i] - eye_off[i];
    turn_vec((float *)(cam + CAM_UP), c, s);
    turn_vec((float *)(cam + CAM_FORWARD), c, s);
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

static void *view_build_hook(float *out, const uint8_t *cam)
{
    note_camera(cam);
    int frame_view = __builtin_return_address(0) == frame_view_return;
    if (cam != battle_camera) {
        if (frame_view)
            placement_view_turned(0.0f);
        return view_build(out, cam);
    }
    poll_keys();
    float degrees = yaw.degrees;
    facing_update(degrees);
    if (frame_view)
        placement_view_turned(degrees);
    if (degrees == 0.0f)
        return view_build(out, cam);
    _Alignas(16) uint8_t copy[CAMERA_SIZE];
    memcpy(copy, cam, CAMERA_SIZE);
    turn_camera(copy, degrees);
    return view_build(out, copy);
}

void yaw_install(uint8_t *exe_base, code_range text)
{
    uint8_t *frame, *entry;
    int n = scan(text, FRAME_CAMERA_PATTERN, &frame);
    if (n != 1) {
        log_line("yaw: frame camera pattern: %d matches; Yaw Offset off", n);
        return;
    }
    n = scan(text, VIEW_BUILD_PATTERN, &entry);
    if (n != 1) {
        log_line("yaw: View build pattern: %d matches; Yaw Offset off", n);
        return;
    }
    battle_camera = hook_rip_target(frame + FRAME_CAMERA_LEA, 3, 7);
    uint8_t *view_call = frame + FRAME_CAMERA_VIEW_CALL;
    if (view_call[0] == 0xE8 && hook_rel32_target(view_call) == entry)
        frame_view_return = view_call + 5;
    else
        log_line("yaw: the frame camera's View build call isn't at +%#x; units drawn as stock when turned",
                 FRAME_CAMERA_VIEW_CALL);

    /* Page near the exe: [0] jump to the hook; [16] the gateway, which runs
     * the stolen bytes and jumps back into View build after them. */
    uint8_t *page = hook_alloc_near(entry);
    if (!page) {
        log_line("yaw: no memory near the exe for the jump; Yaw Offset off");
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
        return;
    }
    uint8_t patch[VIEW_BUILD_STOLEN];
    memset(patch, 0x90, sizeof patch); /* nop out the rest of the stolen bytes */
    patch[0] = 0xE9;
    int32_t rel32 = (int32_t)rel;
    memcpy(patch + 1, &rel32, 4);
    if (!hook_patch(entry, patch, sizeof patch)) {
        log_line("yaw: could not unprotect View build (error %lu); Yaw Offset off", GetLastError());
        return;
    }
    log_line("yaw: View build at RVA %#llx (analysis copy: 0x28b200) hooked; battle camera at RVA %#llx "
             "(0xce1c30); offset at %p; keys ] +15, [ -15, \\ Reset Camera",
             (unsigned long long)(entry - exe_base), (unsigned long long)(battle_camera - exe_base),
             (void *)&yaw.degrees);
}
