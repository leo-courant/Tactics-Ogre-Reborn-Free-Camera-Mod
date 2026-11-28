/* render: draw a map mesh (and optionally the Hidden Sides built for it) from a
 * turned camera, untextured, with back-face culling as the game does it. A quick
 * offline look at the generator's geometry before testing in the game.
 *
 *   render VERTS.bin NEW.bin|- YAW OUT.ppm [tint | cat | ATLAS.rgba [ZOOM CX CZ]]
 *
 * YAW is a Yaw Offset in degrees, as in tools/memscan/turn.py (0 = Default View).
 * Colours are the vertices' baked colours; with "tint", new faces are drawn
 * magenta so they stand out; with "cat" (new faces from an HS_DEBUG build of
 * hstest), grey kept their far side's tile, blue took a better one, brown is
 * earth, green is a castle back's plain masonry in place of a one-off tile
 * (ticket 14). With ATLAS.rgba (the map's 2048x1024 colour atlas as raw RGBA,
 * from tools/hstest/atlas.py), faces are textured and lit by their
 * vertex colours, roughly as the game draws them; ZOOM (1 = whole map) and the
 * map point (CX, CZ) to centre on frame a close-up. Analysis tool only. */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../mod/src/hidden_sides.h"

#define W 1920
#define H 1080
#define AW 2048
#define AH 1024

static hs_vertex *load(const char *path, int *n)
{
    *n = 0;
    if (!strcmp(path, "-"))
        return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    hs_vertex *v = malloc((size_t)size + 36);
    *n = (int)(size / 36);
    if (fread(v, 36, (size_t)*n, f) != (size_t)*n)
        exit(1);
    fclose(f);
    return v;
}

static void rot_y(const float v[3], float deg, float out[3])
{
    float a = deg * (float)M_PI / 180.0f, c = cosf(a), s = sinf(a);
    out[0] = v[0] * c + v[2] * s;
    out[1] = v[1];
    out[2] = -v[0] * s + v[2] * c;
}

static void cross(const float a[3], const float b[3], float o[3])
{
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}

static float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static float zbuf[W * H];
/* PICK="X,Y" in the environment prints what the pixel shows: which mesh (0 map, 1
 * new faces), which triangle, and its UV there. */
static int pick_x = -1, pick_y = -1, pick_pass = -1, pick_tri = -1;
static float pick_u, pick_v;
static uint8_t img[W * H * 3];

int main(int argc, char **argv)
{
    if (argc < 5) {
        fprintf(stderr, "usage: render VERTS.bin NEW.bin|- YAW OUT.ppm [tint]\n");
        return 2;
    }
    int nm, nn;
    hs_vertex *m = load(argv[1], &nm), *nv = load(argv[2], &nn);
    float yaw = strtof(argv[3], NULL);
    int tint = argc > 5 && !strcmp(argv[5], "tint");
    if (getenv("PICK"))
        sscanf(getenv("PICK"), "%d,%d", &pick_x, &pick_y);
    uint8_t *atlas = NULL;
    float zoom = argc > 6 ? strtof(argv[6], NULL) : 1, fx = argc > 8 ? strtof(argv[7], NULL) : NAN,
          fz = argc > 8 ? strtof(argv[8], NULL) : NAN;
    if (argc > 5 && !tint && strcmp(argv[5], "cat")) {
        FILE *af = fopen(argv[5], "rb");
        atlas = malloc((size_t)AW * AH * 4);
        if (!af || fread(atlas, 4, (size_t)AW * AH, af) != (size_t)AW * AH) {
            fprintf(stderr, "can't read atlas %s\n", argv[5]);
            return 1;
        }
        fclose(af);
    }

    /* Default View: forward and up from docs/camera-code.md, turned by yaw. */
    float f0[3] = {-0.612f, -0.5f, -0.612f}, u0[3] = {-0.354f, 0.866f, -0.354f}, f[3], up[3], right[3];
    rot_y(f0, yaw, f), rot_y(u0, yaw, up);
    float fl = sqrtf(dot(f, f));
    for (int i = 0; i < 3; i++)
        f[i] /= fl;
    cross(f, up, right);

    /* The game's front-face winding, from the map's own side faces. */
    int wind = 0;
    for (int t = 0; t < nm / 3; t++) {
        const float *A = m[3 * t].pos, *B = m[3 * t + 1].pos, *C = m[3 * t + 2].pos;
        float u[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]}, v[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]}, g[3];
        cross(u, v, g);
        wind += dot(g, m[3 * t].nrm) > 0 ? 1 : -1;
    }
    float ws = wind >= 0 ? 1.0f : -1.0f;

    /* Fit the map to the image. */
    float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f;
    for (int i = 0; i < nm; i++) {
        float sx = dot(m[i].pos, right), sy = dot(m[i].pos, up);
        x0 = fminf(x0, sx), x1 = fmaxf(x1, sx), y0 = fminf(y0, sy), y1 = fmaxf(y1, sy);
    }
    float scale = fminf((W - 40) / (x1 - x0), (H - 40) / (y1 - y0)) * zoom;
    float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    if (fx == fx) { /* centre on a map point, at the height of the top there */
        float py = 0, best = 1e30f;
        for (int i = 0; i < nm; i++) {
            float d = (m[i].pos[0] - fx) * (m[i].pos[0] - fx) + (m[i].pos[2] - fz) * (m[i].pos[2] - fz);
            if (d < best)
                best = d, py = m[i].pos[1];
        }
        float p[3] = {fx, py, fz};
        cx = dot(p, right), cy = dot(p, up);
    }

    for (int i = 0; i < W * H; i++) {
        zbuf[i] = 1e30f;
        img[3 * i] = 40, img[3 * i + 1] = 70, img[3 * i + 2] = 110;
    }
    for (int pass = 0; pass < 2; pass++) {
        hs_vertex *v = pass ? nv : m;
        int n = pass ? nn : nm;
        for (int t = 0; t < n / 3; t++) {
            const hs_vertex *a = &v[3 * t];
            float u[3] = {a[1].pos[0] - a[0].pos[0], a[1].pos[1] - a[0].pos[1], a[1].pos[2] - a[0].pos[2]};
            float w[3] = {a[2].pos[0] - a[0].pos[0], a[2].pos[1] - a[0].pos[1], a[2].pos[2] - a[0].pos[2]}, g[3];
            cross(u, w, g);
            if (dot(g, f) * ws >= 0) /* facing away from the camera: culled */
                continue;
            float sx[3], sy[3], sz[3];
            for (int i = 0; i < 3; i++) {
                sx[i] = (dot(a[i].pos, right) - cx) * scale + W / 2.0f;
                sy[i] = H / 2.0f - (dot(a[i].pos, up) - cy) * scale;
                sz[i] = dot(a[i].pos, f);
            }
            float col[3] = {0, 0, 0};
            for (int i = 0; i < 3; i++) {
                uint32_t c = a[i].colour;
                col[0] += (float)((c >> 16) & 0xff) / 3, col[1] += (float)((c >> 8) & 0xff) / 3,
                    col[2] += (float)(c & 0xff) / 3;
            }
            if (pass && tint)
                col[0] = 230, col[1] = 40, col[2] = 200;
            if (pass && !strcmp(argc > 5 ? argv[5] : "", "cat")) { /* debug builds: how each piece got its tile */
                static const float cats[6][3] = {{230, 40, 200}, {150, 150, 150}, {60, 120, 230},
                                                 {150, 95, 40},  {230, 40, 200},  {60, 180, 70}};
                int k = (int)lroundf(a[0].nrm[1] * 1000.0f);
                k = k < 0 || k > 5 ? 0 : k;
                col[0] = cats[k][0], col[1] = cats[k][1], col[2] = cats[k][2];
            }
            /* simple light so faces read apart */
            float gl = sqrtf(dot(g, g));
            float L[3] = {0.3f, 0.8f, 0.5f};
            float lit = 0.55f + 0.45f * fabsf(dot(g, L)) / (gl * sqrtf(dot(L, L)));
            int bx0 = (int)fmaxf(0, floorf(fminf(sx[0], fminf(sx[1], sx[2])))),
                bx1 = (int)fminf(W - 1, ceilf(fmaxf(sx[0], fmaxf(sx[1], sx[2]))));
            int by0 = (int)fmaxf(0, floorf(fminf(sy[0], fminf(sy[1], sy[2])))),
                by1 = (int)fminf(H - 1, ceilf(fmaxf(sy[0], fmaxf(sy[1], sy[2]))));
            float d = (sy[1] - sy[2]) * (sx[0] - sx[2]) + (sx[2] - sx[1]) * (sy[0] - sy[2]);
            if (fabsf(d) < 1e-9f)
                continue;
            for (int py = by0; py <= by1; py++)
                for (int px = bx0; px <= bx1; px++) {
                    float qx = px + 0.5f, qy = py + 0.5f;
                    float b0 = ((sy[1] - sy[2]) * (qx - sx[2]) + (sx[2] - sx[1]) * (qy - sy[2])) / d;
                    float b1 = ((sy[2] - sy[0]) * (qx - sx[2]) + (sx[0] - sx[2]) * (qy - sy[2])) / d;
                    float b2 = 1 - b0 - b1;
                    if (b0 < 0 || b1 < 0 || b2 < 0)
                        continue;
                    float z = b0 * sz[0] + b1 * sz[1] + b2 * sz[2];
                    int i = py * W + px;
                    if (z >= zbuf[i] - 1e-4f)
                        continue;
                    zbuf[i] = z;
                    if (pick_x == px && pick_y == py)
                        pick_pass = pass, pick_tri = t, pick_u = b0 * a[0].uv[0] + b1 * a[1].uv[0] + b2 * a[2].uv[0],
                        pick_v = b0 * a[0].uv[1] + b1 * a[1].uv[1] + b2 * a[2].uv[1];
                    if (atlas && !(pass && tint)) {
                        /* texel times vertex colour; the game's bg shader does about this */
                        float tu = b0 * a[0].uv[0] + b1 * a[1].uv[0] + b2 * a[2].uv[0];
                        float tv = b0 * a[0].uv[1] + b1 * a[1].uv[1] + b2 * a[2].uv[1];
                        int ux = (int)floorf(tu * AW), vy = (int)floorf(tv * AH);
                        ux = ux < 0 ? 0 : ux >= AW ? AW - 1 : ux, vy = vy < 0 ? 0 : vy >= AH ? AH - 1 : vy;
                        const uint8_t *tx = &atlas[4 * ((size_t)vy * AW + ux)];
                        float vc[3] = {0, 0, 0}; /* per-pixel vertex colour */
                        for (int k = 0; k < 3; k++) {
                            uint32_t c0 = a[0].colour, c1 = a[1].colour, c2 = a[2].colour;
                            int sh = 16 - 8 * k;
                            vc[k] = b0 * (float)((c0 >> sh) & 0xff) + b1 * (float)((c1 >> sh) & 0xff) +
                                    b2 * (float)((c2 >> sh) & 0xff);
                        }
                        for (int k = 0; k < 3; k++)
                            img[3 * i + k] = (uint8_t)fminf(255, (float)tx[k] * vc[k] / 128.0f);
                    } else {
                        for (int k = 0; k < 3; k++)
                            img[3 * i + k] = (uint8_t)fminf(255, col[k] * lit);
                    }
                }
        }
    }
    if (pick_tri >= 0)
        printf("pick %d,%d: %s triangle %d uv %.4f %.4f\n", pick_x, pick_y, pick_pass ? "new" : "map", pick_tri, pick_u, pick_v);
    FILE *o = fopen(argv[4], "wb");
    fprintf(o, "P6\n%d %d\n255\n", W, H);
    fwrite(img, 1, sizeof img, o);
    fclose(o);
    return 0;
}
