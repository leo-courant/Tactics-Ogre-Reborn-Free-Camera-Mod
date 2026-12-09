/* Effects the map hides (ticket 21).
 *
 * The game draws its effect quads (the braziers' halos at Almorica, spell
 * glows) without testing them against the map's depth: in the Default View
 * nothing ever stands between the camera and an effect, so it never mattered.
 * Once the view is turned, a halo whose brazier stands behind a wall showed
 * through the wall.
 *
 * The effect renderer (RVA 0x50c6c0 area in the analysis copy) records, per
 * emitter, a world matrix (global 0xf34600, command 0x16: a billboard scaled
 * and placed at the emitter), then one quad per particle through a helper
 * (0x4aa270: context, 4 corners, 4 uvs, colour, material). We redirect that
 * call. When the frame's view is turned, the hook casts a ray from the
 * emitter toward the eye through the map and its Hidden Sides
 * (hidden_sides_hook.c); while it is blocked, the quad fades out over
 * FADE_SECONDS, by scaling its colour, and comes back the same way. With no
 * turn the call goes through untouched.
 */

#include <math.h>
#include <string.h>
#include <windows.h>

#include "glow.h"
#include "hidden_sides_hook.h"
#include "hook.h"
#include "log.h"
#include "parts.h"
#include "yaw.h"

/* The effect renderer's quad call: the five arguments, then the call at
 * +0x1c. Unique in .text. */
static const char QUAD_CALL_PATTERN[] =
    "48 8D 45 80 48 89 44 24 20 44 8B 4C 24 34 4C 8D 85 90 00 00 00 48 8D 55 50 49 8B CC "
    "E8 ?? ?? ?? ?? F6 47 1C 02 75 16 48 83 EF 80";
#define QUAD_CALL 0x1c

/* Earlier in the same function: the world matrix's lea (rdx, disp at +0x10,
 * 7 bytes long at +0x0d) before its set-world call. Unique in .text. */
static const char WORLD_PATTERN[] =
    "4C 8B E0 48 8B C8 E8 ?? ?? ?? ?? 48 8B D8 48 89 45 B0 48 8D 15 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ??";
#define WORLD_LEA 0x12

#define FADE_SECONDS 0.12f
#define EMITTERS 16 /* emitters followed at once; more just pop instead of fading */

typedef void (*quad_fn)(void *ctx, const float *corners, const float *uvs, uint32_t colour, void *material);
static quad_fn quad;
static const float *world; /* 4x4, row-major, D3D style: translation in [12..14] */

/* Per emitter, by position: how visible it is now, from 0 to 1. */
static struct {
    float pos[3];
    float shown;
    LONGLONG seen; /* QPC ticks */
} emitters[EMITTERS];

/* The slot following the emitter at p; a new one takes the least recently
 * seen slot, with shown < 0 so the first answer is taken as is. */
static int emitter_at(const float p[3], LONGLONG now)
{
    int oldest = 0;
    for (int i = 0; i < EMITTERS; i++) {
        if (emitters[i].seen && fabsf(emitters[i].pos[0] - p[0]) < 1e-3f && fabsf(emitters[i].pos[1] - p[1]) < 1e-3f &&
            fabsf(emitters[i].pos[2] - p[2]) < 1e-3f)
            return i;
        if (emitters[i].seen < emitters[oldest].seen)
            oldest = i;
    }
    memcpy(emitters[oldest].pos, p, sizeof emitters[oldest].pos);
    emitters[oldest].shown = -1.0f;
    emitters[oldest].seen = now;
    return oldest;
}

static uint32_t scale_colour(uint32_t c, float f)
{
    uint32_t out = 0;
    for (int i = 0; i < 32; i += 8)
        out |= (uint32_t)((float)((c >> i) & 0xff) * f + 0.5f) << i;
    return out;
}

static void quad_hook(void *ctx, const float *corners, const float *uvs, uint32_t colour, void *material)
{
    float to_eye[3];
    const float *p = world + 12;
    if (yaw_view_degrees() == 0.0f || !yaw_frame_to_eye(to_eye) || (p[0] == 0.0f && p[1] == 0.0f && p[2] == 0.0f)) {
        quad(ctx, corners, uvs, colour, material);
        return;
    }
    int blocked = hidden_sides_ray_blocked(p, to_eye);
    if (blocked < 0) {
        quad(ctx, corners, uvs, colour, material);
        return;
    }

    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    int i = emitter_at(p, now.QuadPart);
    float target = blocked ? 0.0f : 1.0f, shown = emitters[i].shown;
    if (shown < 0.0f) {
        shown = target;
    } else { /* later particles of the same emitter in the same frame get dt = 0 */
        float dt = (float)(now.QuadPart - emitters[i].seen) / (float)freq.QuadPart;
        float step = fminf(dt, 0.1f) / FADE_SECONDS;
        shown = shown < target ? fminf(target, shown + step) : fmaxf(target, shown - step);
    }
    emitters[i].shown = shown;
    emitters[i].seen = now.QuadPart;

    if (shown <= 0.0f)
        return;
    quad(ctx, corners, uvs, shown >= 1.0f ? colour : scale_colour(colour, shown), material);
}

void glow_install(uint8_t *exe_base, code_range text)
{
    uint8_t *hit, *whit;
    int n = scan(text, QUAD_CALL_PATTERN, &hit), wn = scan(text, WORLD_PATTERN, &whit);
    if (n != 1 || wn != 1) {
        log_line("glow: effect quad pattern %d matches, world matrix pattern %d; effects not hidden behind walls", n,
                 wn);
        part_off("glow");
        return;
    }
    uint8_t *call = hit + QUAD_CALL;
    quad = (quad_fn)hook_rel32_target(call);
    world = (const float *)hook_rip_target(whit + WORLD_LEA, 3, 7);

    uint8_t *tramp = hook_alloc_near(call);
    if (!tramp) {
        log_line("glow: no memory near the exe for the jump; effects not hidden behind walls");
        part_off("glow");
        return;
    }
    hook_write_jmp_abs(tramp, (const void *)quad_hook);
    int64_t rel = (int64_t)(tramp - (call + 5));
    int32_t rel32 = (int32_t)rel;
    if (rel != rel32 || !hook_patch(call + 1, &rel32, 4)) {
        log_line("glow: could not redirect the effect quad call; effects not hidden behind walls");
        part_off("glow");
        return;
    }
    log_line("glow: effect quad call at RVA %#llx (analysis copy: 0x50c94f) hooked; quad RVA %#llx (0x4aa270), "
             "world matrix RVA %#llx (0xf34600)",
             (unsigned long long)(call - exe_base), (unsigned long long)((uint8_t *)quad - exe_base),
             (unsigned long long)((const uint8_t *)world - exe_base));
}
