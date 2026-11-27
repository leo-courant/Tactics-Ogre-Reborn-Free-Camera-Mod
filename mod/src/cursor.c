/* Camera-relative Input: the cursor keys follow the turned screen (ticket 09).
 *
 * The game reads the cursor directions from one word of input state (RVA
 * 0xce1a2c in the analysis copy): bit 2 up, 3 down, 4 left, 5 right. Two
 * functions turn them into grid directions: the per-frame cursor move
 * (0x35f110) and the facing choice at the end of a turn (0x36bf50). Both map
 * them the same way, by a rotation that depends on the view index and the
 * Cursor Movement Style (docs/camera-code.md, "Cursor directions"):
 *
 *   up -> -z (screen up-right) in the Default View, Style A, and in the right
 *         Bird's-eye View; up -> -x (screen up-left) in the Default View,
 *         Style B, and in the left Bird's-eye View.
 *
 * Because that mapping is a rotation, turning the pressed direction by whole
 * quarter turns turns the grid direction the game picks by the same amount.
 * So while either function runs, we replace the four bits with the pressed
 * direction turned back by q quarter turns, where q brings the chosen grid
 * direction nearest to the pressed screen direction under the turned view,
 * then put the game's bits back. At a turn of 0, q is 0 and nothing is
 * touched.
 *
 * The grid direction the game picks sits beta degrees clockwise of the
 * pressed screen direction in the stock view: +45 in the Default View with
 * Style A, -45 with Style B, 0 in a Bird's-eye View. Turning the view by
 * theta (yaw_view_degrees, clockwise on screen) moves it to beta + theta. We
 * pick q so that beta + theta - 90q lands within 45 degrees, and a tie
 * (exactly 45 off, as in the stock Default View) goes the way the stock
 * game's does, so every Quarter Angle behaves like the stock view.
 */

#include <math.h>
#include <string.h>
#include <windows.h>

#include "cursor.h"
#include "hook.h"
#include "log.h"
#include "yaw.h"

/* The cursor move (RVA 0x35f110). Its first 7 bytes (mov rax,rsp; mov
 * [rax+0x20],r9b) hold no RIP-relative operand. */
static const char CURSOR_MOVE_PATTERN[] =
    "48 8B C4 44 88 48 20 88 50 10 55 53 57 48 8D 68 B1 48 81 EC 00 01 00 00 0F 29 70 B8 48 8B D9 "
    "F3 0F 10 35 ?? ?? ?? ?? 48 89 70 18";
#define CURSOR_MOVE_STOLEN 7

/* The facing choice (RVA 0x36bf50). Its first 6 bytes (push rbx; sub rsp,0x20)
 * move to the gateway. Inside it: lea rcx,[view controller] at +0x35, mov
 * rax,[settings] at +0x56 (Style B flag at +0x2d), mov ecx,[directions] at +0x63. */
static const char FACING_CHOICE_PATTERN[] =
    "40 53 48 83 EC 20 66 83 3D ?? ?? ?? ?? 02 48 8B 41 48 0F B6 50 30 0F B6 DA 75 1A E8 ?? ?? ?? ?? "
    "66 83 F8 FF 0F 8E ?? ?? ?? ?? 0F BF D8 8B C3 48 83 C4 20 5B C3 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? "
    "83 F8 02 74 5D 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 85 C0 75 0D 48 8B 05 ?? ?? ?? ?? 80 78 2D 00 "
    "75 40 8B 0D ?? ?? ?? ?? 8B C1";
#define FACING_CHOICE_STOLEN 6
#define FACING_CTL_LEA 0x35
#define FACING_SETTINGS_MOV 0x56
#define FACING_DIRS_MOV 0x63
#define SETTINGS_STYLE_B 0x2d

#define DIR_BITS (0xfu << 2)

typedef unsigned char (*cursor_move_fn)(void *self, char a, char b, char c, char d, char e);
typedef int (*facing_choice_fn)(void *self);
static cursor_move_fn cursor_move;
static facing_choice_fn facing_choice;

static volatile uint32_t *dirs;      /* the direction word */
static const int *view_index;        /* view controller +0x00 */
static uint8_t *const *settings;     /* pointer to the settings object */

/* Screen order: up, right, down, left. Bit for each. */
static const int SCREEN_BIT[4] = {2, 5, 3, 4};

static int quarter_turns(void)
{
    float theta = yaw_view_degrees();
    if (theta == 0.0f)
        return 0;
    float beta = 0.0f;
    if (*view_index == 0) {
        const uint8_t *s = *settings;
        beta = (s && s[SETTINGS_STYLE_B]) ? -45.0f : 45.0f;
    }
    float v = beta + theta;
    int q = beta < 0.0f ? (int)floorf((v + 45.0f) / 90.0f) : (int)ceilf((v - 45.0f) / 90.0f);
    return q & 3;
}

/* The direction bits turned back by q quarter turns. */
static uint32_t turned(uint32_t word, int q)
{
    uint32_t out = word & ~DIR_BITS;
    for (int i = 0; i < 4; i++)
        if (word & (1u << SCREEN_BIT[i]))
            out |= 1u << SCREEN_BIT[(i - q) & 3];
    return out;
}

/* Turns the bits for one call into the game, and puts the game's back after,
 * unless the call changed them itself. */
static uint32_t begin(int *q, uint32_t *written)
{
    uint32_t original = *dirs;
    *q = quarter_turns();
    *written = original;
    if (*q && (original & DIR_BITS)) {
        *written = turned(original, *q);
        *dirs = *written;
    }
    return original;
}

static void end(uint32_t original, uint32_t written)
{
    if (written != original && *dirs == written)
        *dirs = original;
}

static unsigned char cursor_move_hook(void *self, char a, char b, char c, char d, char e)
{
    int q;
    uint32_t written, original = begin(&q, &written);
    unsigned char r = cursor_move(self, a, b, c, d, e);
    end(original, written);
    return r;
}

static int facing_choice_hook(void *self)
{
    int q;
    uint32_t written, original = begin(&q, &written);
    int r = facing_choice(self);
    end(original, written);
    return r;
}

/* Entry hook: jmp rel32 at entry to a page near the exe that jumps on to
 * hook; the page also holds the gateway (stolen bytes, then a jump back). */
static void *hook_entry(uint8_t *entry, int stolen, const void *hook, const char *what)
{
    uint8_t *page = hook_alloc_near(entry);
    if (!page) {
        log_line("cursor: no memory near the exe for %s; Camera-relative Input off", what);
        return NULL;
    }
    int64_t rel = (int64_t)(page - (entry + 5));
    if (rel != (int32_t)rel) {
        log_line("cursor: %s out of reach; Camera-relative Input off", what);
        return NULL;
    }
    hook_write_jmp_abs(page, hook);
    uint8_t *gateway = page + 16;
    memcpy(gateway, entry, (size_t)stolen);
    hook_write_jmp_abs(gateway + stolen, entry + stolen);
    uint8_t patch[16];
    memset(patch, 0x90, sizeof patch);
    patch[0] = 0xE9;
    int32_t rel32 = (int32_t)rel;
    memcpy(patch + 1, &rel32, 4);
    if (!hook_patch(entry, patch, stolen)) {
        log_line("cursor: could not unprotect %s (error %lu); Camera-relative Input off", what, GetLastError());
        return NULL;
    }
    return gateway;
}

void cursor_install(uint8_t *exe_base, code_range text)
{
    uint8_t *move, *facing;
    int n = scan(text, CURSOR_MOVE_PATTERN, &move);
    int m = scan(text, FACING_CHOICE_PATTERN, &facing);
    if (n != 1 || m != 1) {
        log_line("cursor: patterns: cursor move %d, facing choice %d matches; Camera-relative Input off", n, m);
        return;
    }
    view_index = (const int *)hook_rip_target(facing + FACING_CTL_LEA, 3, 7);
    settings = (uint8_t *const *)hook_rip_target(facing + FACING_SETTINGS_MOV, 3, 7);
    dirs = (volatile uint32_t *)hook_rip_target(facing + FACING_DIRS_MOV, 2, 6);

    void *g1 = hook_entry(facing, FACING_CHOICE_STOLEN, (const void *)facing_choice_hook, "the facing choice");
    if (!g1)
        return;
    facing_choice = (facing_choice_fn)g1;
    void *g2 = hook_entry(move, CURSOR_MOVE_STOLEN, (const void *)cursor_move_hook, "the cursor move");
    if (!g2)
        return; /* the facing choice alone still works */
    cursor_move = (cursor_move_fn)g2;
    log_line("cursor: cursor move at RVA %#llx (analysis copy: 0x35f110) and facing choice at RVA %#llx "
             "(0x36bf50) hooked; directions at RVA %#llx (0xce1a2c), view controller RVA %#llx (0xd6abb0)",
             (unsigned long long)(move - exe_base), (unsigned long long)(facing - exe_base),
             (unsigned long long)((const uint8_t *)dirs - exe_base),
             (unsigned long long)((const uint8_t *)view_index - exe_base));
}
