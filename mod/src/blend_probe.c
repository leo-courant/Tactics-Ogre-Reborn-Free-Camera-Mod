/* Ticket 66's probe: can part of the map be drawn see-through using only the
 * game's own render commands? Analysis only: off unless
 * tools/memscan/blend_probe.py sets `on` in the running game.
 *
 * The map draw (0x37cf30) records its state with the game's command recorders
 * (analysis/camera-grill/facts.md, section 1). Each command is a record taken
 * from the command context's allocator: next pointer, then (payload size << 16
 * | id), then the payload; the context (cmd) holds the list's tail at +0x10
 * and the allocator at +0x18, whose +0x10 is the next free byte. The probe
 * records the same commands around one more draw, of the map's faces in a
 * window between the camera's target and the eye:
 *   0x2b push the render flags (payload: the bits a pop puts back),
 *   0x2d set or clear render flags (bits, on), 0x2c pop,
 *   0x18 blend mode (mode, two vec4), 0x1b a value the game sets 4 for its
 *        translucent panels and 7 for everything else,
 *   0x39 Color (vec4), which the bg vertex shader multiplies into the alpha.
 * No Direct3D 11 call is made (ADR 0003).
 *
 * Found in the game (ticket 66): flag 0x80 on, flag 0x02 off and Color.w < 1
 * fade the window's faces (the defaults below; set `on` to 1). Without 0x80 the
 * draw stays opaque whatever the alpha; with it, the map's own mode 4 blends
 * source alpha over what is behind. Flag 0x02 off stops their depth writes, so
 * the units, drawn after the map, show behind them. Kept, switched off, for
 * ticket 67's see-through window, which will reuse the commands and the split.
 */

#include <math.h>
#include <string.h>
#include <windows.h>

#include "blend_probe.h"
#include "log.h"
#include "yaw.h"

#define CAM_TARGET 0x90
#define CAM_TARGET_OFFSET 0xc0

static volatile struct {
    char marker[16];
    int32_t on;              /* 0 off; else 1 + blend_probe_pass() */
    float alpha;             /* Color.w for the window's faces; 1 records no Color */
    uint32_t flags_on;       /* render flags set for them (pushed and popped) */
    uint32_t flags_off;      /* render flags cleared for them */
    int32_t mode;            /* command 0x18's mode for them, -1 none; 4 with zeros after */
    float va[4], vb[4];      /* its two vec4 */
    int32_t depth;           /* command 0x1b for them, -1 none; 7 after */
    float radius;            /* the window: within this of the line from the centre toward the eye */
    float rise;              /* and reaching this far above the centre */
    int32_t use_point;       /* the centre: point if set, else the battle camera's target */
    float point[3];
    int32_t all;             /* every face of the map, no window */
    uint32_t frames, faces;  /* written: frames drawn with the probe on, the window's faces last frame */
    float centre[3], to_eye[3]; /* written: the window last used */
} probe = {"TORFC-BLEND-PRB", 0, 0.5f, 0x80, 0x02, -1, {0}, {0}, -1, 1.5f, 0.5f, 0, {0}, 0, 0, 0, {0}, {0}};

static float centre[3], to_eye[3];
static uint32_t logged[6]; /* the settings last logged */

int blend_probe_on(void)
{
    if (!probe.on)
        return 0;
    const uint8_t *cam = yaw_battle_camera();
    float d[3];
    if (!cam || !yaw_frame_to_eye(d))
        return 0;
    for (int i = 0; i < 3; i++) {
        centre[i] = probe.use_point ? probe.point[i]
                                    : ((const float *)(cam + CAM_TARGET))[i] + ((const float *)(cam + CAM_TARGET_OFFSET))[i];
        to_eye[i] = d[i];
        probe.centre[i] = centre[i], probe.to_eye[i] = d[i];
    }
    return 1;
}

int blend_probe_pass(void)
{
    return probe.on - 1;
}

int blend_probe_selects(const hs_vertex *t)
{
    if (probe.all)
        return 1;
    float top = fmaxf(t[0].pos[1], fmaxf(t[1].pos[1], t[2].pos[1]));
    if (top < centre[1] + probe.rise)
        return 0;
    float q[4][3];
    for (int i = 0; i < 3; i++) {
        memcpy(q[i], t[i].pos, sizeof q[i]);
        q[3][i] = (t[0].pos[i] + t[1].pos[i] + t[2].pos[i]) / 3.0f;
    }
    float r2 = probe.radius * probe.radius;
    for (int k = 0; k < 4; k++) {
        float w[3] = {q[k][0] - centre[0], q[k][1] - centre[1], q[k][2] - centre[2]};
        float s = w[0] * to_eye[0] + w[1] * to_eye[1] + w[2] * to_eye[2];
        if (s > 0.0f && w[0] * w[0] + w[1] * w[1] + w[2] * w[2] - s * s < r2)
            return 1;
    }
    return 0;
}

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

static void set_flags(void *cmd, uint32_t bits, int on)
{
    uint32_t *p = (uint32_t *)record(cmd, 0x2d, 8);
    p[0] = bits, p[1] = on ? 1 : 0;
}

static void set_mode(void *cmd, int mode, const volatile float *a, const volatile float *b)
{
    uint8_t *p = record(cmd, 0x18, 0x24);
    *(int32_t *)p = mode;
    for (int i = 0; i < 4; i++)
        ((float *)(p + 4))[i] = a ? a[i] : 0.0f, ((float *)(p + 0x14))[i] = b ? b[i] : 0.0f;
}

static void set_colour(void *cmd, float alpha)
{
    float *p = (float *)record(cmd, 0x39, 16);
    p[0] = p[1] = p[2] = 1.0f, p[3] = alpha;
}

void blend_probe_begin(void *cmd, int n)
{
    probe.frames++, probe.faces = (uint32_t)n / 3;
    uint32_t now[6] = {(uint32_t)probe.on, 0, probe.flags_on, probe.flags_off, (uint32_t)probe.mode, (uint32_t)probe.depth};
    memcpy(&now[1], (const void *)&probe.alpha, 4);
    if (memcmp(now, logged, sizeof now)) {
        memcpy(logged, now, sizeof now);
        log_line("blend probe (ticket 66): on %d, alpha %.2f, flags on %#x off %#x, mode %d, 0x1b %d; %d faces in the "
                 "window, centre (%.2f, %.2f, %.2f), toward the eye (%.2f, %.2f, %.2f)",
                 (int)probe.on, (double)probe.alpha, (unsigned)probe.flags_on, (unsigned)probe.flags_off,
                 (int)probe.mode, (int)probe.depth, n / 3, (double)centre[0], (double)centre[1], (double)centre[2],
                 (double)to_eye[0], (double)to_eye[1], (double)to_eye[2]);
    }
    if (blend_probe_pass() != 0)
        return;
    uint32_t mask = probe.flags_on | probe.flags_off;
    if (mask) {
        *(uint32_t *)record(cmd, 0x2b, 4) = mask;
        if (probe.flags_on)
            set_flags(cmd, probe.flags_on, 1);
        if (probe.flags_off)
            set_flags(cmd, probe.flags_off, 0);
    }
    if (probe.mode >= 0)
        set_mode(cmd, probe.mode, probe.va, probe.vb);
    if (probe.depth >= 0)
        *(int32_t *)record(cmd, 0x1b, 4) = probe.depth;
    if (probe.alpha != 1.0f)
        set_colour(cmd, probe.alpha);
}

void blend_probe_end(void *cmd)
{
    if (blend_probe_pass() != 0)
        return;
    if (probe.alpha != 1.0f)
        set_colour(cmd, 1.0f);
    if (probe.depth >= 0)
        *(int32_t *)record(cmd, 0x1b, 4) = 7;
    if (probe.mode >= 0)
        set_mode(cmd, 4, NULL, NULL);
    if (probe.flags_on | probe.flags_off)
        record(cmd, 0x2c, 0);
}
