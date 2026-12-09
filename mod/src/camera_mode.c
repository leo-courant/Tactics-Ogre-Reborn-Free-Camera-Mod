/* Camera Mode (tickets 08 and 10): the controller side, Awaiting Input, and
 * the camera actions the keyboard and mouse side (kbm.c) shares.
 *
 * The game reads the pad only through XInputGetState, imported from
 * XINPUT9_1_0.dll and called through one import slot: by the pad poll
 * (0x10a420 in the analysis copy) and once more at 0x0b76d1. We redirect
 * that slot, so every pad state the game sees passes through filter() first.
 * The pad poll runs once a frame, so its call for pad 0 is also the mod's
 * per-frame tick for the keyboard and mouse and for the settings file.
 *
 * Awaiting Input. The game's per-frame camera input (0x3a7cc0) is what lets
 * the player step the view and zoom with the right stick. It is called only
 * from the player-control states (seven call sites: the free cursor, picking
 * a square, menus...), never while an action, an AI turn or dialogue plays.
 * So the mod treats "the camera input ran within the last 0.1 s" as Awaiting
 * Input: Camera Mode is available exactly where the game itself would let
 * the player move its camera. The hook counts calls, remembers its callers,
 * and sets a zoom bit in the input word for one call when the wheel asks for
 * a zoom step (integer work only, so the caller's xmm registers reach the
 * game's code untouched), then tail-calls the game's function.
 *
 * In Gameplay Mode the pad state goes to the game as read, except for two
 * short-lived things that only follow Camera Mode: inputs still held when it
 * ended stay hidden until let go (so the game never sees them as a fresh
 * press), and a quick tap of the Camera Mode button is replayed.
 *
 * In Camera Mode (the Camera Mode button held, entered while Awaiting Input;
 * LT by default) the game gets a neutral pad, with one exception: the
 * D-pad's up/down becomes the right stick's up/down alone, so the game steps
 * its own zoom (it was the camera stick's up/down until ticket 65).
 *   - Camera stick left/right (ticket 64, ADR 0007): a push past STICK_START
 *     starts a Free Turn at once, faster the further the stick leans, and
 *     the view stays wherever the stick comes back to the middle (no
 *     settle). With the flick setting on (the default), a push let go within
 *     FLICK_SECONDS is a Quarter Turn instead: an eased turn on to the next
 *     Quarter Angle that way from where the view was heading, so flicks
 *     chain. Off, every push turns freely.
 *   - Camera stick up/down (ticket 65, ADR 0007): the Tilt, held smoothly. A
 *     push mostly up or down past TILT_START tilts at a speed growing with
 *     the push (the square of how far past TILT_DEAD it is, times the speed
 *     setting) until the stick is back inside TILT_DEAD. Up raises the
 *     camera (from 30 toward 45 degrees). Only in the Default View: in a
 *     Bird's-eye View the push does nothing (yaw_tilt_by).
 *   - Reset button (L3): Reset Camera, eased: the turn to 0, the tilt to 30.
 *   - The Camera Mode button let go within TAP_SECONDS, with nothing else
 *     touched: the game gets a press of TAP_REPLAY_SECONDS (so L2's Chariot
 *     Tarot keeps working).
 * Letting go, or the game no longer Awaiting Input, ends Camera Mode and
 * keeps the Yaw Offset. While the keyboard's Camera Mode is on, the pad is
 * neutral too. Speeds, the flick, inverts and bindings come from settings.c.
 *
 * If a part a turned view needs didn't start (parts.c, ADR 0009), the hook
 * passes every pad state through untouched and never runs the keyboard and
 * mouse's tick: Camera Mode is off for the session, and the settings file is
 * still read.
 */

#include <math.h>
#include <string.h>
#include <windows.h>
#include <xinput.h>

#include "camera_mode.h"
#include "ground.h"
#include "hook.h"
#include "kbm.h"
#include "log.h"
#include "parts.h"
#include "settings.h"
#include "yaw.h"

/* The camera input (RVA 0x3a7cc0). Its first 10 bytes (two stores of
 * callee-saved registers into the shadow space) hold no RIP-relative operand.
 * mov r14d, [input word] at +0x1c. */
static const char CAMERA_INPUT_PATTERN[] =
    "48 89 5C 24 10 48 89 74 24 20 4C 89 44 24 18 57 41 54 41 55 41 56 41 57 48 83 EC 60 "
    "44 8B 35 ?? ?? ?? ?? 49 8B F8 45 8B FE";
#define CAMERA_INPUT_STOLEN 10
#define CAMERA_INPUT_WORD_MOV 0x1c
/* Its zoom bits in the input word (the I and K keys, the right stick's
 * up/down): it steps once per press, and waits for both to clear. */
#define ZOOM_IN_BIT 0x2000000u
#define ZOOM_OUT_BIT 0x4000000u
/* In the pad poll: call [rip+disp32] to XInputGetState. */
#define PAD_POLL_CALL 0x44

#define AWAITING_SECONDS 0.1   /* the camera input ran this recently */
#define TRIGGER_DOWN 30        /* XINPUT_GAMEPAD_TRIGGER_THRESHOLD */
#define TAP_SECONDS 0.25       /* a Camera Mode button let go sooner is a tap */
#define TAP_REPLAY_SECONDS 0.07
#define TAP_REPLAY_POLLS 3
#define STICK_START 0.5f       /* a stick gesture starts past this */
#define STICK_CENTRE 0.3f      /* and ends back inside this */
#define FLICK_SECONDS 0.2      /* a push let go sooner is a Quarter Turn */
#define TILT_START 0.3f        /* a push mostly up or down past this starts a tilt */
#define TILT_DEAD 0.2f         /* which tilts past this, and ends back inside it */
/* Pushing the stick right (or a Quarter Turn right) turns the view the way
 * the game's own right-stick view step does: its right Bird's-eye View turns
 * the map anticlockwise on screen, which is a falling Yaw Offset (cursor.c:
 * the offset turns the map clockwise). */
#define RIGHT_TURN (-1)

typedef DWORD(WINAPI *get_state_fn)(DWORD index, XINPUT_STATE *state);
static get_state_fn real_get_state;

typedef uintptr_t (*camera_input_fn)(void *a, void *b, void *c, void *d);
static camera_input_fn camera_input;
static volatile LONG camera_input_calls;
#define MAX_CALLERS 16
static void *volatile callers[MAX_CALLERS];
static uint8_t *exe_base;
static volatile uint32_t *input_word;
static volatile LONG zoom_steps;   /* asked for: + in, - out */
static uint32_t zoom_set;          /* the bit set on the last call, cleared on the next */

static uintptr_t camera_input_hook(void *a, void *b, void *c, void *d)
{
    camera_input_calls++;
    void *from = __builtin_return_address(0);
    for (int i = 0; i < MAX_CALLERS; i++) {
        if (callers[i] == from)
            break;
        if (!callers[i]) {
            callers[i] = from;
            break;
        }
    }
    if (zoom_set) {
        *input_word &= ~zoom_set;
        zoom_set = 0;
    } else if (zoom_steps) {
        int in = zoom_steps > 0;
        zoom_set = in ? ZOOM_IN_BIT : ZOOM_OUT_BIT;
        if (in)
            InterlockedDecrement(&zoom_steps);
        else
            InterlockedIncrement(&zoom_steps);
        *input_word |= zoom_set;
    }
    __attribute__((musttail)) return camera_input(a, b, c, d);
}

static double now_seconds(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER t;
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart / (double)freq.QuadPart;
}

/* Logs each new caller of the camera input, once. */
static void note_callers(void)
{
    static int logged;
    while (logged < MAX_CALLERS && callers[logged]) {
        log_line("camera mode: camera input called from RVA %#llx: Awaiting Input",
                 (unsigned long long)((uint8_t *)callers[logged] - exe_base));
        logged++;
    }
}

static int awaiting_input(double now)
{
    static LONG seen_calls;
    static double seen_at = -1.0;
    LONG c = camera_input_calls;
    if (c != seen_calls) {
        seen_calls = c;
        seen_at = now;
        note_callers();
    }
    return seen_at >= 0.0 && now - seen_at < AWAITING_SECONDS;
}

/* ---- Camera actions, shared with kbm.c ---- */

static float wrap(float d)
{
    d = fmodf(d, 360.0f);
    return d < 0.0f ? d + 360.0f : d;
}

/* The next Quarter Angle from base in direction dir (+1: a rising offset). */
static float next_quarter(float base, int dir)
{
    float k = base / 90.0f;
    float q = dir > 0 ? floorf(k + 0.01f) + 1.0f : ceilf(k - 0.01f) - 1.0f;
    return wrap(q * 90.0f);
}

static void quarter_turn_from(float base, int right, const char *by)
{
    float q = next_quarter(base, right ? RIGHT_TURN : -RIGHT_TURN);
    ground_note_turn(1); /* about the cursor (ticket 72) */
    yaw_animate_to(q);
    log_line("camera mode: Quarter Turn to %.0f degrees (%s)", (double)q, by);
}

/* From where the Yaw Offset is heading, so a turn during a turn adds to it. */
void camera_quarter_turn(int right, const char *by)
{
    quarter_turn_from(yaw_target_degrees(), right, by);
}

void camera_free_turn(float degrees_right)
{
    ground_note_turn(1);
    yaw_turn_by((float)RIGHT_TURN * degrees_right);
}

void camera_free_turn_end(const char *by)
{
    log_line("camera mode: Free Turn (%s) let go at %.1f degrees", by, (double)yaw_offset_degrees());
}

void camera_reset(const char *by)
{
    ground_note_turn(0); /* about the middle of the screen, as before ticket 72 */
    yaw_animate_to(0.0f);
    yaw_tilt_animate_to(30.0f);
    log_line("camera mode: Reset Camera (%s)", by);
}

int camera_tilt(float degrees_up)
{
    if (!yaw_tilt_by(degrees_up))
        return 0;
    ground_note_tilt();
    return 1;
}

void camera_tilt_end(const char *by)
{
    log_line("camera mode: tilt (%s) let go at %.1f degrees", by, (double)yaw_tilt_degrees());
}

void camera_zoom_step(int in)
{
    InterlockedAdd(&zoom_steps, in ? 1 : -1);
}

/* ---- The controller ---- */

enum { GESTURE_NONE, GESTURE_TURN, GESTURE_TILT };

typedef struct {
    int camera_mode, button_was_down;
    double entered_at;
    int touched;             /* anything but the Camera Mode button used: not a tap */
    int reset_was_down;
    int gesture, stick_wait; /* stick_wait: deflected on entry; wait for the centre */
    double gesture_at;
    int gesture_right, turned; /* turned: the Free Turn has moved the view */
    int tilt_moved, tilt_refused; /* this tilt changed the Tilt / was refused */
    int zoom_logged;         /* the D-pad zoom last logged: +1 up, -1 down, 0 none */
    float gesture_base;      /* where the Yaw Offset was heading when the push began */
    /* After Camera Mode: inputs hidden until let go, and the tap replay. */
    WORD hide_buttons;
    int hide_lt, hide_rt, hide_ls, hide_rs;
    uint32_t replay;         /* the button being replayed */
    double replay_until;
    int replay_polls;
    double last_t;
} pad_state;

static pad_state pads[XUSER_MAX_COUNT];

static float axis(SHORT v)
{
    return v < 0 ? (float)v / 32768.0f : (float)v / 32767.0f;
}

static float stick_size(SHORT x, SHORT y)
{
    float fx = axis(x), fy = axis(y);
    return sqrtf(fx * fx + fy * fy);
}

/* Whether a binding (a button bit, PAD_LT or PAD_RT) is held. */
static int held(const XINPUT_GAMEPAD *g, uint32_t b)
{
    if (b == PAD_LT)
        return g->bLeftTrigger > TRIGGER_DOWN;
    if (b == PAD_RT)
        return g->bRightTrigger > TRIGGER_DOWN;
    return (g->wButtons & b) != 0;
}

/* The camera stick's turn ends: a flick (with the setting on) is a Quarter
 * Turn from where the view was heading when it began; anything else leaves
 * the view where it is. */
static void end_turn(pad_state *p, double now)
{
    if (settings_get()->flick_quarter_turn && now - p->gesture_at < FLICK_SECONDS)
        quarter_turn_from(p->gesture_base, p->gesture_right, "stick flick");
    else if (p->turned)
        camera_free_turn_end("stick");
    p->gesture = GESTURE_NONE;
}

static void end_tilt(pad_state *p)
{
    if (p->tilt_moved)
        camera_tilt_end("stick");
    p->gesture = GESTURE_NONE;
}

/* One pad state in Camera Mode: steers the camera, and returns what the game
 * gets (neutral, or just the right stick's up/down for the zoom, from the
 * D-pad). */
static XINPUT_GAMEPAD camera_mode_input(pad_state *p, const XINPUT_GAMEPAD *g, double now, float dt)
{
    const settings *s = settings_get();
    XINPUT_GAMEPAD out;
    memset(&out, 0, sizeof out);
    uint32_t mode = s->pad_camera_mode;
    WORD others = g->wButtons & (WORD)~(mode <= 0xffff ? mode : 0);
    if (others || (mode != PAD_LT && g->bLeftTrigger > TRIGGER_DOWN) ||
        (mode != PAD_RT && g->bRightTrigger > TRIGGER_DOWN) || stick_size(g->sThumbLX, g->sThumbLY) > STICK_CENTRE ||
        stick_size(g->sThumbRX, g->sThumbRY) > STICK_CENTRE)
        p->touched = 1;
    int reset_down = held(g, s->pad_reset_camera);
    if (reset_down && !p->reset_was_down)
        camera_reset("controller");
    p->reset_was_down = reset_down;

    /* The zoom, from the D-pad: the game reads it from the right stick's Y,
     * one step a push. */
    int zoom = ((g->wButtons & XINPUT_GAMEPAD_DPAD_UP) != 0) - ((g->wButtons & XINPUT_GAMEPAD_DPAD_DOWN) != 0);
    if (zoom && zoom != p->zoom_logged)
        log_line("camera mode: zoom %s (d-pad)", zoom > 0 ? "up" : "down");
    p->zoom_logged = zoom;
    if (s->invert_dpad_zoom)
        zoom = -zoom;
    out.sThumbRY = zoom > 0 ? 32767 : zoom < 0 ? -32768 : 0;

    SHORT sx = s->pad_left_stick ? g->sThumbLX : g->sThumbRX, sy = s->pad_left_stick ? g->sThumbLY : g->sThumbRY;
    float x = axis(sx), y = axis(sy), size = stick_size(sx, sy);
    if (p->stick_wait) {
        if (size < STICK_CENTRE)
            p->stick_wait = 0;
        return out;
    }
    switch (p->gesture) {
    case GESTURE_NONE:
        if (size > STICK_START && fabsf(x) >= fabsf(y)) {
            p->gesture = GESTURE_TURN;
            p->gesture_at = now;
            p->gesture_right = (x > 0.0f) != (s->invert_stick_turn != 0);
            p->gesture_base = yaw_target_degrees();
            p->turned = 0;
        } else if (fabsf(y) > TILT_START && fabsf(y) > fabsf(x)) {
            p->gesture = GESTURE_TILT;
            p->tilt_moved = p->tilt_refused = 0;
        }
        break;
    case GESTURE_TURN: {
        if (size < STICK_CENTRE) {
            end_turn(p, now);
            break;
        }
        /* A flick chained onto an eased turn lets that turn run on. */
        if (s->flick_quarter_turn && yaw_animating() && now - p->gesture_at < FLICK_SECONDS)
            break;
        float u = (fabsf(x) - 0.25f) / 0.75f;
        u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
        float deg = s->stick_turn_speed * u * u * dt;
        if (deg > 0.0f) {
            camera_free_turn(p->gesture_right ? deg : -deg);
            p->turned = 1;
        }
        break;
    }
    case GESTURE_TILT:
        if (size < TILT_DEAD)
            end_tilt(p);
        break;
    }
    if (p->gesture == GESTURE_TILT) {
        float u = (fabsf(y) - TILT_DEAD) / (1.0f - TILT_DEAD);
        u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
        float deg = s->stick_tilt_speed * u * u * dt * (y > 0.0f ? 1.0f : -1.0f) * (s->invert_stick_tilt ? -1.0f : 1.0f);
        if (deg != 0.0f) {
            if (camera_tilt(deg))
                p->tilt_moved = 1;
            else if (!p->tilt_refused) {
                p->tilt_refused = 1;
                log_line("camera mode: tilt left as it is: not the Default View at rest (stick)");
            }
        }
    }
    return out;
}

static void enter_camera_mode(pad_state *p, const XINPUT_GAMEPAD *g, double now)
{
    const settings *s = settings_get();
    p->camera_mode = 1;
    p->entered_at = now;
    p->touched = 0;
    p->gesture = GESTURE_NONE;
    p->zoom_logged = 0;
    p->stick_wait = s->pad_left_stick ? stick_size(g->sThumbLX, g->sThumbLY) >= STICK_CENTRE
                                      : stick_size(g->sThumbRX, g->sThumbRY) >= STICK_CENTRE;
    p->reset_was_down = held(g, s->pad_reset_camera);
    p->replay_until = 0.0;
    p->replay_polls = 0;
    log_line("camera mode: on (controller, while Awaiting Input)");
}

/* Whatever is still held stays hidden from the game until let go. */
static void hide_held(pad_state *p, const XINPUT_GAMEPAD *g)
{
    p->hide_buttons = g->wButtons;
    p->hide_lt = g->bLeftTrigger > TRIGGER_DOWN;
    p->hide_rt = g->bRightTrigger > TRIGGER_DOWN;
    p->hide_ls = stick_size(g->sThumbLX, g->sThumbLY) >= STICK_CENTRE;
    p->hide_rs = stick_size(g->sThumbRX, g->sThumbRY) >= STICK_CENTRE;
}

static void leave_camera_mode(pad_state *p, const XINPUT_GAMEPAD *g, double now, int button_down)
{
    if (p->gesture == GESTURE_TURN)
        end_turn(p, now);
    else if (p->gesture == GESTURE_TILT)
        end_tilt(p);
    p->camera_mode = 0;
    p->gesture = GESTURE_NONE;
    hide_held(p, g);
    double t = now - p->entered_at;
    if (!button_down && !p->touched && t < TAP_SECONDS) {
        p->replay = settings_get()->pad_camera_mode;
        p->replay_until = now + TAP_REPLAY_SECONDS;
        p->replay_polls = TAP_REPLAY_POLLS;
        log_line("camera mode: off; tap (%.0f ms) passed to the game", t * 1000.0);
    } else {
        log_line("camera mode: off (%s, after %.2f s)", button_down ? "no longer Awaiting Input" : "button let go", t);
    }
}

/* Gameplay Mode: the state as read, less what's still hidden from Camera
 * Mode, plus the tap replay. */
static void gameplay_input(pad_state *p, XINPUT_GAMEPAD *g, double now)
{
    p->hide_buttons &= g->wButtons;
    g->wButtons &= ~p->hide_buttons;
    if (p->hide_lt && g->bLeftTrigger <= TRIGGER_DOWN)
        p->hide_lt = 0;
    if (p->hide_lt)
        g->bLeftTrigger = 0;
    if (p->hide_rt && g->bRightTrigger <= TRIGGER_DOWN)
        p->hide_rt = 0;
    if (p->hide_rt)
        g->bRightTrigger = 0;
    if (p->hide_ls && stick_size(g->sThumbLX, g->sThumbLY) < STICK_CENTRE)
        p->hide_ls = 0;
    if (p->hide_ls)
        g->sThumbLX = g->sThumbLY = 0;
    if (p->hide_rs && stick_size(g->sThumbRX, g->sThumbRY) < STICK_CENTRE)
        p->hide_rs = 0;
    if (p->hide_rs)
        g->sThumbRX = g->sThumbRY = 0;
    if (p->replay_polls > 0 || now < p->replay_until) {
        if (p->replay == PAD_LT)
            g->bLeftTrigger = 255;
        else if (p->replay == PAD_RT)
            g->bRightTrigger = 255;
        else
            g->wButtons |= (WORD)p->replay;
        if (p->replay_polls > 0)
            p->replay_polls--;
    }
}

static int hidden(const pad_state *p, uint32_t b)
{
    if (b == PAD_LT)
        return p->hide_lt;
    if (b == PAD_RT)
        return p->hide_rt;
    return (p->hide_buttons & b) != 0;
}

static void filter(DWORD index, XINPUT_GAMEPAD *g, double now, int awaiting)
{
    pad_state *p = &pads[index];
    float dt = p->last_t > 0.0 ? (float)(now - p->last_t) : 0.0f;
    dt = dt < 0.0f ? 0.0f : dt > 0.1f ? 0.1f : dt;
    p->last_t = now;
    uint32_t mode = settings_get()->pad_camera_mode;
    int down = held(g, mode);

    if (kbm_camera_mode()) {
        /* The keyboard's Camera Mode: the pad is neutral, and whatever it
         * holds stays hidden once that ends. */
        if (p->camera_mode)
            leave_camera_mode(p, g, now, 1);
        hide_held(p, g);
        p->button_was_down = down;
        memset(g, 0, sizeof *g);
        return;
    }
    if (p->camera_mode && (!down || !awaiting))
        leave_camera_mode(p, g, now, down);
    else if (!p->camera_mode && down && !p->button_was_down && awaiting && !hidden(p, mode))
        enter_camera_mode(p, g, now);
    p->button_was_down = down;

    if (p->camera_mode) {
        XINPUT_GAMEPAD raw = *g;
        *g = camera_mode_input(p, &raw, now, dt);
        return;
    }
    gameplay_input(p, g, now);
}

static DWORD WINAPI get_state_hook(DWORD index, XINPUT_STATE *state)
{
    DWORD r = real_get_state(index, state);
    static DWORD thread;
    if (!thread) {
        thread = GetCurrentThreadId();
        log_line("camera mode: pad read on thread %lu", thread);
    }
    double now = now_seconds();
    int awaiting = awaiting_input(now);
    if (!parts_turning()) { /* a needed part is off: Camera Mode off for the session (ticket 84) */
        if (index == 0 && GetCurrentThreadId() == thread)
            settings_poll();
        return r;
    }
    if (index == 0 && GetCurrentThreadId() == thread) {
        settings_poll();
        kbm_tick(now, awaiting);
    }
    if (index >= XUSER_MAX_COUNT || !state)
        return r;
    if (r == ERROR_SUCCESS)
        filter(index, &state->Gamepad, now, awaiting);
    else if (pads[index].camera_mode || pads[index].last_t > 0.0)
        memset(&pads[index], 0, sizeof pads[index]); /* unplugged */
    return r;
}

int camera_mode_install(uint8_t *base, code_range text, uint8_t *pad_poll)
{
    exe_base = base;
    uint8_t *entry;
    int n = scan(text, CAMERA_INPUT_PATTERN, &entry);
    if (n != 1) {
        log_line("camera mode: camera input pattern: %d matches; Camera Mode off", n);
        return 0;
    }
    uint8_t *call = pad_poll + PAD_POLL_CALL;
    if (call[0] != 0xFF || call[1] != 0x15) {
        log_line("camera mode: the pad poll's XInputGetState call isn't at +%#x; Camera Mode off", PAD_POLL_CALL);
        return 0;
    }
    void **slot = (void **)hook_rip_target(call, 2, 6);
    input_word = (volatile uint32_t *)hook_rip_target(entry + CAMERA_INPUT_WORD_MOV, 3, 7);

    const char *why;
    void *gateway = hook_entry(entry, CAMERA_INPUT_STOLEN, (const void *)camera_input_hook, &why);
    if (!gateway) {
        log_line("camera mode: camera input: %s; Camera Mode off", why);
        return 0;
    }
    camera_input = (camera_input_fn)gateway;

    DWORD old;
    if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old)) {
        log_line("camera mode: could not unprotect the XInputGetState import (error %lu); Camera Mode off",
                 GetLastError());
        return 0;
    }
    real_get_state = (get_state_fn)*slot;
    *slot = (void *)get_state_hook;
    VirtualProtect(slot, sizeof *slot, old, &old);
    log_line("camera mode: camera input at RVA %#llx (analysis copy: 0x3a7cc0) hooked, input word at RVA %#llx "
             "(0xce1a20); XInputGetState import at RVA %#llx (0x65b9a0) redirected",
             (unsigned long long)(entry - base), (unsigned long long)((const uint8_t *)input_word - base),
             (unsigned long long)((uint8_t *)slot - base));
    return 1;
}
