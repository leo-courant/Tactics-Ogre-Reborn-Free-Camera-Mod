/* Keyboard and mouse Camera Mode (ticket 10).
 *
 * The game reads the keyboard and mouse from its window messages, which its
 * main loop takes with PeekMessageW(PM_REMOVE), then TranslateMessage and
 * DispatchMessageW (0x1602f3...0x16036f in the analysis copy), and reads the
 * pointer with GetCursorPos. Its other PeekMessageW calls only look for
 * WM_QUIT without removing anything. (DirectInput is used only for generic
 * game controllers; the one GetAsyncKeyState call reads Shift during text
 * input.) So we redirect two imports:
 *   - PeekMessageW: each input message the loop removes passes through
 *     on_message(). One the mod takes is turned into WM_NULL before the game
 *     sees it, so TranslateMessage makes no WM_CHAR from it either.
 *   - GetCursorPos: in Camera Mode it returns where the pointer was when
 *     Camera Mode began, so the game's hover and picking stay put. Meanwhile
 *     the real pointer is parked in the middle of the game's window, so the
 *     mouse can move every way even if it began at an edge (ticket 65: a
 *     pointer at the top edge couldn't tilt up), and goes back where it was
 *     when Camera Mode ends.
 *
 * The keys (settings.c; defaults Tab, R, T, F, all unused by the game in a
 * Battle):
 *   - Quarter Turn left/right: a Quarter Turn per press while Awaiting Input;
 *     otherwise the key goes to the game.
 *   - Reset Camera: at any time; the key is kept from the game only while
 *     Awaiting Input.
 *   - Camera Mode, held while Awaiting Input: every key, button and mouse
 *     message is kept from the game (and the pad is neutral). Moving the
 *     mouse left and right is a Free Turn (ticket 64, ADR 0007): each frame
 *     the pointer's movement turns the camera and the pointer is put back.
 *     The view stays where the mouse stops; nothing settles. Moving it up
 *     and down tilts the camera (ticket 65): up raises it, from 30 toward 45
 *     degrees, in the Default View only. Each wheel notch is one step of the
 *     game's zoom (camera_zoom_step). R / T still make Quarter Turns.
 *     Letting go, losing focus, or the game no longer Awaiting Input ends it
 *     and keeps the Yaw Offset and the Tilt.
 * A key the mod took on the way down is also taken on the way up, and its
 * auto-repeats with it.
 *
 * on_message runs on the window's thread, kbm_tick on the pad poll's; they
 * share only flags and counters.
 */

#include <windows.h>

#include "camera_mode.h"
#include "hook.h"
#include "kbm.h"
#include "log.h"
#include "parts.h"
#include "settings.h"

typedef BOOL(WINAPI *peek_fn)(MSG *, HWND, UINT, UINT, UINT);
typedef BOOL(WINAPI *cursor_fn)(POINT *);
static peek_fn real_peek;
static cursor_fn real_cursor;

static volatile LONG awaiting;     /* from the tick */
static volatile LONG mode;         /* Camera Mode on: set by the tick */
static volatile LONG mode_key;     /* the Camera Mode key is held, pressed while Awaiting Input */
static volatile LONG turns_left, turns_right, resets, wheel;
static volatile POINT anchor;      /* the pointer when Camera Mode began */
static POINT park;                 /* where the real pointer is kept meanwhile */
static unsigned char taken[256];   /* keys whose press the mod took */

static int on_key_down(int vk, int repeat)
{
    if (vk <= 0 || vk > 255)
        return 0;
    if (repeat)
        return taken[vk];
    const settings *s = settings_get();
    int acting = awaiting || mode, take = 0;
    if (vk == s->key_camera_mode) {
        if (awaiting) {
            mode_key = 1;
            take = 1;
        }
    } else if (vk == s->key_turn_left || vk == s->key_turn_right) {
        if (acting) {
            InterlockedIncrement(vk == s->key_turn_left ? &turns_left : &turns_right);
            take = 1;
        }
    } else if (vk == s->key_reset_camera) {
        InterlockedIncrement(&resets);
        take = acting;
    } else {
        take = mode != 0;
    }
    taken[vk] = (unsigned char)take;
    return take;
}

static int on_key_up(int vk)
{
    if (vk <= 0 || vk > 255)
        return 0;
    if (vk == settings_get()->key_camera_mode)
        mode_key = 0;
    int t = taken[vk];
    taken[vk] = 0;
    return t || mode;
}

static int xbutton(WPARAM wp)
{
    return HIWORD(wp) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2;
}

/* Returns 1 to keep the message from the game. */
static int on_message(const MSG *m)
{
    switch (m->message) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        return on_key_down((int)m->wParam, (m->lParam & 0x40000000) != 0);
    case WM_KEYUP:
    case WM_SYSKEYUP:
        return on_key_up((int)m->wParam);
    case WM_CHAR:
    case WM_SYSCHAR:
    case WM_DEADCHAR:
    case WM_SYSDEADCHAR:
        return mode != 0;
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK:
        return on_key_down(VK_MBUTTON, 0) || mode;
    case WM_MBUTTONUP:
        return on_key_up(VK_MBUTTON);
    case WM_XBUTTONDOWN:
    case WM_XBUTTONDBLCLK:
        return on_key_down(xbutton(m->wParam), 0) || mode;
    case WM_XBUTTONUP:
        return on_key_up(xbutton(m->wParam));
    case WM_MOUSEWHEEL:
        if (mode)
            InterlockedAdd(&wheel, (SHORT)HIWORD(m->wParam));
        return mode != 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_RBUTTONDBLCLK:
    case WM_MOUSEHWHEEL:
        return mode != 0;
    case WM_KILLFOCUS:
    case WM_ACTIVATEAPP:
        if (m->message == WM_KILLFOCUS || !m->wParam)
            mode_key = 0;
        return 0;
    }
    return 0;
}

static BOOL WINAPI peek_hook(MSG *m, HWND hwnd, UINT lo, UINT hi, UINT flags)
{
    BOOL got = real_peek(m, hwnd, lo, hi, flags);
    if (got && m && (flags & PM_REMOVE) && on_message(m))
        m->message = WM_NULL;
    return got;
}

static BOOL WINAPI cursor_hook(POINT *p)
{
    if (mode && p) {
        p->x = anchor.x;
        p->y = anchor.y;
        return TRUE;
    }
    return real_cursor(p);
}

int kbm_camera_mode(void)
{
    return mode != 0;
}

static LONG take_all(volatile LONG *n)
{
    return InterlockedExchange(n, 0);
}

/* How long the mouse is still before a Free Turn's resting angle is logged. */
#define REST_LOG_SECONDS 0.25

void kbm_tick(double now, int await)
{
    static int wheel_left, turning, tilting, tilt_refused;
    static double entered_at, moved_at, tilted_at;
    if (!real_peek)
        return;
    awaiting = await;
    const settings *s = settings_get();

    for (LONG n = take_all(&turns_left); n > 0; n--)
        camera_quarter_turn(0, "keyboard");
    for (LONG n = take_all(&turns_right); n > 0; n--)
        camera_quarter_turn(1, "keyboard");
    if (take_all(&resets))
        camera_reset("keyboard");

    if (!mode && mode_key && await) {
        POINT p = {0, 0};
        if (real_cursor)
            real_cursor(&p);
        anchor.x = p.x, anchor.y = p.y;
        park = p;
        RECT r;
        HWND w = GetForegroundWindow();
        if (w && GetClientRect(w, &r) && r.right > r.left && r.bottom > r.top) {
            POINT c = {(r.left + r.right) / 2, (r.top + r.bottom) / 2};
            if (ClientToScreen(w, &c))
                park = c;
        }
        SetCursorPos(park.x, park.y);
        wheel_left = 0, turning = 0, tilting = 0, tilt_refused = 0;
        take_all(&wheel);
        entered_at = now;
        mode = 1;
        log_line("camera mode: on (keyboard, while Awaiting Input)");
    } else if (mode && (!mode_key || !await)) {
        mode = 0;
        if (turning)
            camera_free_turn_end("mouse");
        if (tilting)
            camera_tilt_end("mouse");
        SetCursorPos(anchor.x, anchor.y);
        log_line("camera mode: off (keyboard: %s, after %.2f s)", !mode_key ? "key let go" : "no longer Awaiting Input",
                 now - entered_at);
    }
    if (!mode)
        return;

    POINT p;
    if (real_cursor && real_cursor(&p)) {
        LONG dx = p.x - park.x, dy = p.y - park.y; /* dy: down the screen */
        if (dx || dy)
            SetCursorPos(park.x, park.y);
        if (dx) {
            float deg = (float)dx * s->mouse_turn_speed;
            camera_free_turn(s->invert_mouse_turn ? -deg : deg);
            turning = 1;
            moved_at = now;
        } else if (turning && now - moved_at > REST_LOG_SECONDS) {
            camera_free_turn_end("mouse");
            turning = 0;
        }
        if (dy) {
            float deg = -(float)dy * s->mouse_tilt_speed;
            if (camera_tilt(s->invert_mouse_tilt ? -deg : deg)) {
                tilting = 1;
                tilted_at = now;
            } else if (!tilt_refused) {
                tilt_refused = 1;
                log_line("camera mode: tilt left as it is: not the Default View at rest (mouse)");
            }
        } else if (tilting && now - tilted_at > REST_LOG_SECONDS) {
            camera_tilt_end("mouse");
            tilting = 0;
        }
    }
    wheel_left += (int)take_all(&wheel);
    while (wheel_left >= WHEEL_DELTA || wheel_left <= -WHEEL_DELTA) {
        int up = wheel_left > 0;
        wheel_left += up ? -WHEEL_DELTA : WHEEL_DELTA;
        camera_zoom_step(up != (s->invert_wheel_zoom != 0));
        log_line("camera mode: zoom %s (wheel)", up ? "up" : "down");
    }
}

void kbm_install(uint8_t *exe_base)
{
    void **peek = hook_import_slot(exe_base, "USER32.dll", "PeekMessageW");
    void **cursor = hook_import_slot(exe_base, "USER32.dll", "GetCursorPos");
    if (!peek || !cursor) {
        log_line("kbm: PeekMessageW or GetCursorPos import not found; keyboard and mouse Camera Mode off");
        part_off("keyboard and mouse");
        return;
    }
    void *old;
    if (!hook_write_slot(cursor, (void *)cursor_hook, &old)) {
        log_line("kbm: could not redirect GetCursorPos; keyboard and mouse Camera Mode off");
        part_off("keyboard and mouse");
        return;
    }
    real_cursor = (cursor_fn)old;
    if (!hook_write_slot(peek, (void *)peek_hook, &old)) {
        log_line("kbm: could not redirect PeekMessageW; keyboard and mouse Camera Mode off");
        part_off("keyboard and mouse");
        return;
    }
    real_peek = (peek_fn)old;
    log_line("kbm: PeekMessageW import at RVA %#llx and GetCursorPos import at RVA %#llx redirected",
             (unsigned long long)((uint8_t *)peek - exe_base), (unsigned long long)((uint8_t *)cursor - exe_base));
}
