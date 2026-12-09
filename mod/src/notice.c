/* The Version Notice (ticket 83): a small line in the screen's top left corner
 * that says the mod is loaded, and which version.
 *
 * Where it draws. Each frame the game records its whole picture as one list of
 * render commands, then plays it, both on its main thread (the frame record
 * function, RVA 0x2c1860 in the analysis copy, called just before the list is
 * played at 0x1dedff). The function begins the frame, lets the current screen
 * record its draws into the frame's list (at the exe's global 0xce37f0, +0x60),
 * adds the layers (0x1985d0), and ends with a jmp to the function that closes
 * the list (0x298090). The mod points that jmp at its own function, which
 * records the notice's draw and then closes the list: drawn last, over
 * everything, on every screen the game draws. No Direct3D 11 call, and nothing
 * from the game's files: the text is the mod's own 5 x 9 pixel font
 * (notice_text.c), one rectangle per run of lit pixels.
 *
 * How it draws. The commands are the game's own (format: docs/camera-code.md,
 * "Render flags"), as its untextured fills record them (0x273270): vertex
 * format 0x64 (a colour, then x, y, z as floats; 0x40 is the PSP's "through"
 * mode, positions already on the screen), primitive 6, the PSP's sprites: two
 * vertices, opposite corners, per rectangle. Through positions are in the
 * game's 480 x 270 screen, which the renderer stretches over its render target
 * (the scissor command does the same, 0x16d550), y down. The notice is laid out
 * in the render target's pixels, so each font pixel is a whole number of them,
 * and divided down to that screen. Around the draw the render flags are pushed
 * and the depth test and writes, blending, alpha test, lighting and stencil
 * cleared, then popped. The vertices are the DLL's own: the list is played
 * right after it is recorded, on the same thread, before the next frame.
 *
 * When. The plain line shows until the title screen is left: the game's title
 * screen object (Title::MasterControl, a singleton at 0xf30e48, created by
 * 0x4247d0, cleared by its destructor) has been seen and is gone again, which
 * a loaded save or a started new game does. With parts off, the line says so
 * and stays until the first Battle starts (yaw.c's battle camera). A notice
 * once gone doesn't come back. If the title object isn't found, the plain line
 * shows for the first 30 seconds of drawing; if the battle camera isn't, the
 * parts-off line goes with the title screen.
 *
 * Analysis switch: memscan finds the marker (tools/memscan/notice.py), to try
 * the other place to draw or the other screen spaces in one session, or to show
 * the line again. Not a player setting. */

#include <string.h>
#include <windows.h>

#include "hook.h"
#include "log.h"
#include "notice.h"
#include "notice_text.h"
#include "parts.h"
#include "yaw.h"

#ifndef MOD_VERSION
#define MOD_VERSION "dev" /* mod/build.sh passes mod/VERSION */
#endif

/* The frame record function, whole (RVA 0x2c1860 in the analysis copy). Unique
 * in .text. */
static const char FRAME_PATTERN[] =
    "48 89 5C 24 08 57 48 83 EC 20 E8 ?? ?? ?? ?? 0F B7 15 ?? ?? ?? ?? 0F B7 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? "
    "48 0F BF 05 ?? ?? ?? ?? 48 8D 1D ?? ?? ?? ?? 48 8B 1C C3 48 85 DB 74 0A E8 ?? ?? ?? ?? 48 8B C8 FF D3 "
    "48 8B 3D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B D8 E8 ?? ?? ?? ?? 4C 8B C3 48 8B D0 48 8B CF E8 ?? ?? ?? ?? "
    "48 8B 5C 24 30 48 83 C4 20 5F E9 ?? ?? ?? ??";
#define FRAME_HEIGHT 0x0f    /* movzx edx, word [frame height] (7 bytes) */
#define FRAME_WIDTH 0x16     /* movzx ecx, word [frame width] (7 bytes) */
#define FRAME_LIST_CALL 0x53 /* call: the frame's command list (0x298100) */
#define FRAME_LAYERS_CALL 0x61 /* call: the layers (0x1985d0), the list in rdx */
#define FRAME_CLOSE_JMP 0x70 /* jmp: close the list (0x298090) */

/* Title::MasterControl's creation: or [rbx+0x1c0], 0x4000; mov [singleton],
 * rbx; ... (RVA 0x42489a in the analysis copy, in 0x4247d0). Unique. */
static const char TITLE_PATTERN[] =
    "81 8B C0 01 00 00 00 40 00 00 48 89 1D ?? ?? ?? ?? 83 3D ?? ?? ?? ?? 01 0F 94 C0 88 83 59 02 00 00 "
    "80 A3 BD 01 00 00 FD";
#define TITLE_STORE 0x0a /* mov [rip+disp32], rbx (7 bytes) */

/* A small function that loads the renderer global (RVA 0x298060 in the
 * analysis copy; the global is 0xf6c780). Unique. Only read: the render target
 * bound last (renderer +0x980210; its width at +0x10, height +0x14), the one
 * the notice draws into. */
static const char RENDERER_PATTERN[] =
    "40 53 48 83 EC 20 48 8B D9 4C 8B CA 48 8B 0D ?? ?? ?? ?? 41 B8 13 00 00 00 48 8B D3 48 8B 01 FF 90 B0 02 00 00";
#define RENDERER_LOAD 0x0c /* mov rcx, [rip+disp32] (7 bytes) */
#define RENDERER_TARGET 0x980210

#define FLAGS_CLEARED (0x01 | 0x02 | 0x04 | 0x08 | 0x10 | 0x40 | 0x80)
#define FORMAT_FILL 0x64 /* colour, float x y z, through */
#define PRIM_SPRITES 6
#define SCREEN_W 480.0f /* the game's screen for through positions */
#define SCREEN_H 270.0f
#define FALLBACK_MS 30000

static volatile struct {
    char marker[16];
    uint32_t on;    /* 0: draw nothing */
    uint32_t where; /* 0: last in the frame's list; 1: before the layers */
    uint32_t space; /* through positions: 0 the 480 x 270 screen, 1 -1..1 (y up), 2 the target's pixels */
    uint32_t force; /* 1: show the current line whatever the screen */
    uint32_t frames; /* written by the mod: frames recorded, for fps */
} sw = {"TORFC-NOTICE-SW", 1, 0, 0, 0, 0};

typedef void (*close_fn)(void);
typedef uint8_t *(*list_fn)(void);
typedef void (*layers_fn)(void *self, void *cmd, void *layers);
static close_fn close_list;
static list_fn frame_list;
static layers_fn layers;

static const volatile uint16_t *frame_w, *frame_h;
static void *const volatile *title_slot;
static uint8_t *const volatile *renderer_slot;

/* ---- when ---- */

static ULONGLONG first_frame;
static int title_seen, title_left, battle_seen, gone;

/* The line to show this frame, or NULL. */
static const char *current_text(void)
{
    static char plain[64], parts[192];
    ULONGLONG now = GetTickCount64();
    if (!first_frame) {
        first_frame = now;
        int n = parts_off();
        wsprintfA(plain, "Free Camera %s", MOD_VERSION);
        wsprintfA(parts, "Free Camera %s: %d part%s off, the game may have updated.\nSee tor-free-camera.log", MOD_VERSION,
                  n, n == 1 ? "" : "s");
        if (n)
            log_line("notice: first frame: %d part%s off (%s); the notice says so until the first Battle", n,
                     n == 1 ? "" : "s", parts_off_names());
        else
            log_line("notice: first frame: all parts on; the notice shows until the title screen is left%s",
                     title_slot ? "" : " (not found: for 30 seconds)");
    }
    void *title = title_slot ? *title_slot : NULL;
    if (title && !title_seen) {
        title_seen = 1;
        log_line("notice: title screen up after %.1f s (Title::MasterControl at %p)",
                 (double)(now - first_frame) / 1000.0, title);
    }
    if (title_seen && !title && !title_left) {
        title_left = 1;
        log_line("notice: title screen left after %.1f s", (double)(now - first_frame) / 1000.0);
    }
    int battle = yaw_battle_on();
    if (battle == 1 && !battle_seen) {
        battle_seen = 1;
        log_line("notice: first Battle after %.1f s", (double)(now - first_frame) / 1000.0);
    }
    int with_parts = parts_off() > 0;
    if (sw.force)
        return with_parts ? parts : plain;
    if (gone)
        return NULL;
    int shown;
    if (with_parts && battle >= 0)
        shown = !battle_seen;
    else if (title_slot)
        shown = !title_left;
    else
        shown = now - first_frame < FALLBACK_MS;
    if (!shown) {
        gone = 1;
        log_line("notice: gone after %.1f s", (double)(now - first_frame) / 1000.0);
        return NULL;
    }
    return with_parts ? parts : plain;
}

/* ---- what ---- */

typedef struct {
    uint32_t colour; /* 0xAABBGGRR; white and black read the same either way round */
    float x, y, z;
} sprite_vertex;

#define MAX_RECTS 2048
static notice_rect rects[MAX_RECTS];
static sprite_vertex verts[2 * MAX_RECTS];
static int nverts;

/* The render target's size in pixels: the one bound last, else the frame's
 * size, else 1920 x 1080. Returns which. */
static const char *target_size(int *w, int *h)
{
    const uint8_t *r = renderer_slot ? *renderer_slot : NULL;
    const uint8_t *rt = r ? *(uint8_t *const *)(r + RENDERER_TARGET) : NULL;
    if (rt) {
        *w = *(const int *)(rt + 0x10), *h = *(const int *)(rt + 0x14);
        if (*w >= 320 && *h >= 200 && *w <= 16384 && *h <= 16384)
            return "the render target";
    }
    if (frame_w) {
        *w = *frame_w, *h = *frame_h;
        if (*w >= 320 && *h >= 200)
            return "the frame's size";
    }
    *w = 1920, *h = 1080;
    return "the default";
}

static void build(const char *text, int tw, int th, int space)
{
    int s = notice_scale(th), margin = 3 * s, w, h;
    int n = notice_layout(text, margin, margin, s, tw - 2 * margin, rects, MAX_RECTS, &w, &h);
    float kx = SCREEN_W / (float)tw, ky = SCREEN_H / (float)th, oy = 0.0f;
    if (space == 1)
        kx = 2.0f / (float)tw, ky = -2.0f / (float)th, oy = 1.0f;
    else if (space == 2)
        kx = ky = 1.0f;
    float ox = space == 1 ? -1.0f : 0.0f;
    for (int i = 0; i < n; i++) {
        uint32_t c = rects[i].shadow ? 0xff000000u : 0xffffffffu;
        verts[2 * i] = (sprite_vertex){c, ox + (float)rects[i].x * kx, oy + (float)rects[i].y * ky, 0.0f};
        verts[2 * i + 1] = (sprite_vertex){c, ox + (float)(rects[i].x + rects[i].w) * kx,
                                           oy + (float)(rects[i].y + rects[i].h) * ky, 0.0f};
    }
    nverts = 2 * n;
    char one_line[192];
    lstrcpynA(one_line, text, sizeof one_line);
    for (char *p = one_line; *p; p++)
        if (*p == '\n')
            *p = ' ';
    log_line("notice: \"%s\" laid out for a %d x %d target, font pixel %d: %d x %d pixels, %d rectangles", one_line,
             tw, th, s, w, h, n);
}

/* ---- the commands (ticket 66) ---- */

static uint8_t *record(void *cmd, uint32_t id, uint32_t size)
{
    uint8_t *c = cmd, *alloc = *(uint8_t **)(c + 0x18);
    uint8_t *r = *(uint8_t **)(alloc + 0x10);
    *(uint8_t **)(alloc + 0x10) = r + 0x10 + size;
    *(uint64_t *)r = 0;
    *(uint32_t *)(r + 8) = size << 16 | id;
    **(uint8_t ***)(c + 0x10) = r;
    *(uint8_t **)(c + 0x10) = r;
    return r + 0x10;
}

static void draw(void *cmd)
{
    const char *text = current_text();
    if (!text || !sw.on || !cmd)
        return;
    static const char *built;
    static int bw, bh, bspace = -1;
    int tw, th;
    const char *from = target_size(&tw, &th);
    if (text != built || tw != bw || th != bh || (int)sw.space != bspace) {
        if (tw != bw || th != bh)
            log_line("notice: target %d x %d, from %s", tw, th, from);
        built = text, bw = tw, bh = th, bspace = (int)sw.space;
        build(text, tw, th, bspace);
    }
    if (!nverts)
        return;
    *(uint32_t *)record(cmd, 0x2b, 4) = FLAGS_CLEARED; /* push the flags */
    uint32_t *f = (uint32_t *)record(cmd, 0x2d, 8);
    f[0] = FLAGS_CLEARED, f[1] = 0;
    float *colour = (float *)record(cmd, 0x39, 16); /* as the game leaves it after its own panels */
    colour[0] = colour[1] = colour[2] = colour[3] = 1.0f;
    *(uint32_t *)record(cmd, 0x2a, 4) = FORMAT_FILL;
    *(const void **)record(cmd, 0x09, 8) = verts;
    uint32_t *d = (uint32_t *)record(cmd, 0x24, 8);
    d[0] = PRIM_SPRITES, d[1] = (uint32_t)nverts;
    record(cmd, 0x2c, 0); /* pop the flags */
}

static void close_hook(void)
{
    sw.frames++;
    if (sw.where == 0)
        draw(frame_list());
    close_list();
}

static void layers_hook(void *self, void *cmd, void *list)
{
    if (sw.where == 1)
        draw(cmd);
    layers(self, cmd, list);
}

/* ---- install ---- */

static int redirect(uint8_t *insn, uint8_t *page, const void *to)
{
    hook_write_jmp_abs(page, to);
    int64_t rel = (int64_t)(page - (insn + 5));
    int32_t rel32 = (int32_t)rel;
    return rel == rel32 && hook_patch(insn + 1, &rel32, 4);
}

void notice_install(uint8_t *exe_base, code_range text)
{
    uint8_t *frame, *title, *renderer;
    int n = scan(text, FRAME_PATTERN, &frame);
    if (n != 1 || frame[FRAME_LIST_CALL] != 0xE8 || frame[FRAME_LAYERS_CALL] != 0xE8 ||
        frame[FRAME_CLOSE_JMP] != 0xE9) {
        log_line("notice: frame record pattern: %d matches; Version Notice off", n);
        part_off("version notice");
        return;
    }
    if (scan(text, TITLE_PATTERN, &title) == 1) {
        title_slot = (void *const volatile *)hook_rip_target(title + TITLE_STORE, 3, 7);
    } else {
        log_line("notice: title screen pattern not found once; the notice shows for 30 seconds");
        part_off("title screen");
    }
    if (scan(text, RENDERER_PATTERN, &renderer) == 1)
        renderer_slot = (uint8_t *const volatile *)hook_rip_target(renderer + RENDERER_LOAD, 3, 7);
    else
        log_line("notice: renderer pattern not found once; the notice is laid out for the frame's size");
    frame_h = (const volatile uint16_t *)hook_rip_target(frame + FRAME_HEIGHT, 3, 7);
    frame_w = (const volatile uint16_t *)hook_rip_target(frame + FRAME_WIDTH, 3, 7);
    frame_list = (list_fn)hook_rel32_target(frame + FRAME_LIST_CALL);
    layers = (layers_fn)hook_rel32_target(frame + FRAME_LAYERS_CALL);
    close_list = (close_fn)hook_rel32_target(frame + FRAME_CLOSE_JMP);

    uint8_t *page = hook_alloc_near(frame);
    if (!page) {
        log_line("notice: no memory near the exe for the jump; Version Notice off");
        part_off("version notice");
        return;
    }
    if (!redirect(frame + FRAME_CLOSE_JMP, page, (const void *)close_hook)) {
        log_line("notice: could not redirect the frame record's jmp; Version Notice off");
        part_off("version notice");
        return;
    }
    if (!redirect(frame + FRAME_LAYERS_CALL, page + 16, (const void *)layers_hook))
        log_line("notice: could not redirect the layers call (only analysis's where=1 needs it)");
    log_line("notice: frame record at RVA %#llx (analysis copy: 0x2c1860) hooked; list close RVA %#llx (0x298090), "
             "title screen at RVA %#llx (0xf30e48), renderer at RVA %#llx (0xf6c780); switch at %p",
             (unsigned long long)(frame - exe_base), (unsigned long long)((uint8_t *)close_list - exe_base),
             title_slot ? (unsigned long long)((const uint8_t *)title_slot - exe_base) : 0ull,
             renderer_slot ? (unsigned long long)((const uint8_t *)renderer_slot - exe_base) : 0ull,
             (void *)&sw.on);
}
