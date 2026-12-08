/* check: ticket 34 round 5, the geometry checks. Renders a map as the game's
 * camera sees it at the four Quarter Angles (Default View: orthographic, 30
 * degrees down, back faces culled, cut-out texels see-through) and measures:
 *
 *   bare     visible pixels whose face has no solid behind it: the point just
 *            behind the face is not closed in x and in z (for each axis, the
 *            nearest face along +a or along -a must face away from the point);
 *            the game's flat strips and the mod's sheets both fail this.
 *   seeinto  pixels whose ray enters a solid without a front face (the nearest
 *            face, cut-outs ignored, faces away from the camera and the point in
 *            front of it is closed), or through a cut-out texel more than a step
 *            above the solid's underside (rock points belong on the lowest row).
 *   holes    sky pixels enclosed by the map (cut-outs on).
 *   slits    sky between faces narrower than 1/4 cell (closing of the
 *            silhouette, cut-outs off).
 *   slivers  pieces of the silhouette narrower than 1/8 cell (opening).
 *   stiltpx  visible pixels on a stilt: a column at most two cells wide hanging
 *            more than 3 steps below the body around it (the solid's underside,
 *            top-hat over a disc of radius 1.25 cells).
 *   changed  (0 degrees only) pixels that differ from the stock mesh alone.
 * and per map (solid as drawn on a turned view): stilt area and volume, and the
 * base: the volume of the solid thicker than the game's own fringe (75th
 * percentile of the stock fringe's thickness).
 *
 *   check STOCK.bin ATLAS.rgba NEW0.bin|- NEWT.bin|- HIDE.txt|- OUT [YAWS]
 *
 * NEW0: new faces drawn at 0 degrees; NEWT and HIDE (stock triangle numbers, one
 * per line) on turned views. OUT-YAW.ppm: the render with flags tinted (bare red,
 * seeinto magenta, holes cyan, slits blue, slivers green, stilts orange).
 * Analysis tool only (analysis/ticket34/r5).
 *
 * Ticket 62: copied unchanged from ticket 58's copy (analysis/ticket58/vis/src/check.c) into
 * tools/mapview/, whose mapview.py builds and runs it for its pictures with CLEAN=1 NOIMG=1
 * CELLS=1 SOLID=FILE FRAME=FILE (all described below, near the end of main). The checks still
 * run and print their numbers; mapview reads only the pictures, the cell files and the camera. */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    float pos[3], nrm[3];
    uint32_t colour;
    float uv[2];
} V;

#define W 1920
#define H 1080
#define AW 2048
#define AH 1024
#define STEP 0.40824829f
#define OFFN(r) (fabsf((r)->on[1]) > 0.3f ? 0.05f : 0.02f) /* behind a top: a little more than tops stand above their sides */

typedef struct {
    V v[3];
    float on[3]; /* outward unit normal, from the winding */
    int src;     /* 0 stock, 1 new */
    int internal; /* solid on both sides (between two cells' blocks): no boundary, skipped by the rays */
    int helper;   /* round 7: a backing, skirt, lid or ledge (drawn, but no boundary of the solid: skipped by the rays) */
} tri;

static V *load(const char *path, int *n)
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
    V *v = malloc((size_t)size + 36);
    *n = (int)(size / 36);
    if (fread(v, 36, (size_t)*n, f) != (size_t)*n)
        exit(1);
    fclose(f);
    return v;
}

static void rot_y(const float v[3], float deg, float out[3])
{
    float a = deg * (float)M_PI / 180.0f, c = cosf(a), s = sinf(a);
    out[0] = v[0] * c + v[2] * s, out[1] = v[1], out[2] = -v[0] * s + v[2] * c;
}
static void cross(const float a[3], const float b[3], float o[3])
{
    o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0];
}
static float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* ---- the scene drawn at one angle ---- */
static tri *T;
static int nt;
static float ws; /* winding sign of the game's front faces */
static uint8_t *atlas;

static void add(const V *v, int n, int src, const uint8_t *skip)
{
    for (int t = 0; t < n / 3; t++) {
        if (skip && skip[t])
            continue;
        tri *r = &T[nt++];
        memcpy(r->v, &v[3 * t], sizeof r->v);
        float u[3], w[3], g[3];
        for (int k = 0; k < 3; k++)
            u[k] = v[3 * t + 1].pos[k] - v[3 * t].pos[k], w[k] = v[3 * t + 2].pos[k] - v[3 * t].pos[k];
        cross(u, w, g);
        float l = sqrtf(dot(g, g));
        for (int k = 0; k < 3; k++)
            r->on[k] = l > 0 ? g[k] * ws / l : 0;
        r->src = src, r->internal = 0, r->helper = 0;
        if (src == 1) { /* round 7's helpers: a side off the cell edges (a hundredth inside, or behind a rounded
                           corner), or a top marked as a lid (an up normal with a trace of x and of z) */
            const float *n0 = v[3 * t].nrm;
            if (n0[1] > 0.7f && n0[0] != 0 && n0[2] != 0)
                r->helper = 1;
            else if (fabsf(r->on[1]) < 0.3f && (fabsf(r->on[0]) > 0.99f || fabsf(r->on[2]) > 0.99f)) {
                float a = fabsf(r->on[0]) > 0.99f ? r->v[0].pos[0] : r->v[0].pos[2];
                if (fabsf(a - roundf(a)) > 3e-3f)
                    r->helper = 1;
            }
            r->internal = r->helper;
        }
    }
}

/* ---- inside test: rays along +-x and +-z ---- */
#define BY 0.1f
#define BS 0.25f
typedef struct {
    int axis, other; /* ray axis (0 x, 2 z) and the horizontal axis across it */
    float y0, s0;
    int ny, ns;
    int *start, *idx;
} accel;
static accel AX, AZ;
static float ymin_all, ymax_all, bb[4]; /* x0 x1 z0 z1 */

static void build_accel(accel *a, int axis)
{
    a->axis = axis, a->other = axis ? 0 : 2;
    a->y0 = ymin_all - 0.5f, a->s0 = (axis ? bb[0] : bb[2]) - 0.5f;
    a->ny = (int)((ymax_all - a->y0) / BY) + 3;
    a->ns = (int)(((axis ? bb[1] : bb[3]) - a->s0) / BS) + 3;
    int nb = a->ny * a->ns;
    int *cnt = calloc((size_t)nb + 1, sizeof(int));
    for (int pass = 0; pass < 2; pass++) {
        for (int t = 0; t < nt; t++) {
            if (fabsf(T[t].on[axis]) < 0.02f)
                continue;
            float ylo = 1e30f, yhi = -1e30f, slo = 1e30f, shi = -1e30f;
            for (int k = 0; k < 3; k++) {
                ylo = fminf(ylo, T[t].v[k].pos[1]), yhi = fmaxf(yhi, T[t].v[k].pos[1]);
                slo = fminf(slo, T[t].v[k].pos[a->other]), shi = fmaxf(shi, T[t].v[k].pos[a->other]);
            }
            int iy0 = (int)floorf((ylo - a->y0) / BY), iy1 = (int)floorf((yhi - a->y0) / BY);
            int is0 = (int)floorf((slo - a->s0) / BS), is1 = (int)floorf((shi - a->s0) / BS);
            if (iy0 < 0) iy0 = 0;
            if (is0 < 0) is0 = 0;
            if (iy1 >= a->ny) iy1 = a->ny - 1;
            if (is1 >= a->ns) is1 = a->ns - 1;
            for (int iy = iy0; iy <= iy1; iy++)
                for (int is = is0; is <= is1; is++) {
                    int b = iy * a->ns + is;
                    if (pass == 0)
                        cnt[b + 1]++;
                    else
                        a->idx[a->start[b] + cnt[b]++] = t;
                }
        }
        if (pass == 0) {
            a->start = malloc(sizeof(int) * ((size_t)nb + 1));
            a->start[0] = 0;
            for (int b = 0; b < nb; b++)
                a->start[b + 1] = a->start[b] + cnt[b + 1];
            a->idx = malloc(sizeof(int) * ((size_t)a->start[nb] + 1));
            memset(cnt, 0, sizeof(int) * ((size_t)nb + 1));
        }
    }
    free(cnt);
}

/* Nearest face along the ray from p in direction sign along the accel's axis:
 * +1 if it faces along the ray (p is behind it), -1 if it faces p, 0 none. */
static int last_hit;
static float last_t;
static int ray(const accel *a, const float p[3], int sign)
{
    last_hit = -1, last_t = 1e30f;
    int iy = (int)floorf((p[1] - a->y0) / BY), is = (int)floorf((p[a->other] - a->s0) / BS);
    if (iy < 0 || iy >= a->ny || is < 0 || is >= a->ns)
        return 0;
    int b = iy * a->ns + is, res = 0;
    float best = 1e30f;
    for (int i = a->start[b]; i < a->start[b + 1]; i++) {
        const tri *r = &T[a->idx[i]];
        if (r->internal)
            continue;
        float A[2] = {r->v[0].pos[1], r->v[0].pos[a->other]}, B[2] = {r->v[1].pos[1], r->v[1].pos[a->other]},
              C[2] = {r->v[2].pos[1], r->v[2].pos[a->other]}, q[2] = {p[1], p[a->other]};
        float d = (B[1] - C[1]) * (A[0] - C[0]) + (C[0] - B[0]) * (A[1] - C[1]);
        if (fabsf(d) < 1e-9f)
            continue;
        float w0 = ((B[1] - C[1]) * (q[0] - C[0]) + (C[0] - B[0]) * (q[1] - C[1])) / d;
        float w1 = ((C[1] - A[1]) * (q[0] - C[0]) + (A[0] - C[0]) * (q[1] - C[1])) / d;
        float w2 = 1 - w0 - w1;
        if (w0 < -1e-6f || w1 < -1e-6f || w2 < -1e-6f)
            continue;
        float x = w0 * r->v[0].pos[a->axis] + w1 * r->v[1].pos[a->axis] + w2 * r->v[2].pos[a->axis];
        float t = (x - p[a->axis]) * (float)sign;
        if (t > 1e-4f && t < best)
            best = t, res = r->on[a->axis] * (float)sign > 0 ? 1 : -1, last_hit = a->idx[i];
    }
    last_t = best;
    return res;
}

/* Closed in x and z: for each axis, the nearest face one way or the other faces away from p. */
static int inside(const float p[3])
{
    return (ray(&AX, p, 1) == 1 || ray(&AX, p, -1) == 1) && (ray(&AZ, p, 1) == 1 || ray(&AZ, p, -1) == 1);
}

/* Closed all round: the nearest face along each of +x, -x, +z, -z faces away from p
 * (for the solid's columns, so that two sheets meeting in an L are not a body). */
static int inside4(const float p[3])
{
    return ray(&AX, p, 1) == 1 && ray(&AX, p, -1) == 1 && ray(&AZ, p, 1) == 1 && ray(&AZ, p, -1) == 1;
}

/* A side face with the solid on its outer side too (just in front of it, at three
 * points, inside() holds) is between two blocks: the game's riser behind a lower
 * cell that the lower cell's block covers. Rays pass it. */
static void mark_internal(void)
{
    static unsigned char flag[1 << 22];
    for (int t = 0; t < nt && t < (1 << 22); t++) {
        flag[t] = 0;
        const tri *r = &T[t];
        if (fabsf(r->on[1]) > 0.3f)
            continue;
        int all = 1;
        for (int k = 0; k < 3 && all; k++) {
            float p[3];
            for (int j = 0; j < 3; j++)
                p[j] = (r->v[0].pos[j] + r->v[1].pos[j] + r->v[2].pos[j]) / 3 * 0.4f + r->v[k].pos[j] * 0.6f + 0.03f * r->on[j];
            all = inside(p);
        }
        flag[t] = (unsigned char)all;
    }
    for (int t = 0; t < nt && t < (1 << 22); t++)
        T[t].internal = flag[t] || T[t].helper;
}

/* Is the point q, just behind a visible face with outward normal on, inside a body?
 * A side face needs its closing face straight behind it (the nearest face along -on
 * faces away), and the other axis closed one way or the other; a top, inside().
 * *fin: an axis side whose nearest face behind is an off-axis face less than a cell
 * away (a new wall standing past a tower's rounded corner). */
static int backed(const float q[3], const float on[3], int *fin)
{
    *fin = 0;
    if (fabsf(on[1]) > 0.3f || (fabsf(on[0]) < 0.9f && fabsf(on[2]) < 0.9f))
        return inside(q);
    int x = fabsf(on[0]) >= fabsf(on[2]);
    const accel *own = x ? &AX : &AZ, *oth = x ? &AZ : &AX;
    int r = ray(own, q, on[x ? 0 : 2] > 0 ? -1 : 1);
    if (r == -1 && last_hit >= 0 && T[last_hit].src == 1 && last_t < 0.03f && dot(T[last_hit].on, on) > 0.99f) {
        /* round 7: a backing a hundredth behind the face (the same facing): look past it */
        float q2[3] = {q[0] - 0.03f * on[0], q[1], q[2] - 0.03f * on[2]};
        r = ray(own, q2, on[x ? 0 : 2] > 0 ? -1 : 1);
    }
    if (r != 1) {
        if (last_hit >= 0 && last_t < 1.0f && fabsf(T[last_hit].on[0]) > 0.2f && fabsf(T[last_hit].on[2]) > 0.2f)
            *fin = 1;
        return 0;
    }
    return ray(oth, q, 1) == 1 || ray(oth, q, -1) == 1;
}

/* ---- the stock tops, for columns ---- */
typedef struct {
    float x0, z0;
    int nx, nz;
    int *start, *idx;
} topgrid;
static topgrid TG;
static const V *SM;
static int SN;

static void build_tops(void)
{
    TG.x0 = bb[0] - 1, TG.z0 = bb[2] - 1;
    TG.nx = (int)(bb[1] - TG.x0) + 3, TG.nz = (int)(bb[3] - TG.z0) + 3;
    int nb = TG.nx * TG.nz;
    int *cnt = calloc((size_t)nb + 1, sizeof(int));
    for (int pass = 0; pass < 2; pass++) {
        for (int t = 0; t < SN / 3; t++) {
            if (SM[3 * t].nrm[1] < 0.3f)
                continue;
            float x0 = 1e30f, x1 = -1e30f, z0 = 1e30f, z1 = -1e30f;
            for (int k = 0; k < 3; k++)
                x0 = fminf(x0, SM[3 * t + k].pos[0]), x1 = fmaxf(x1, SM[3 * t + k].pos[0]),
                z0 = fminf(z0, SM[3 * t + k].pos[2]), z1 = fmaxf(z1, SM[3 * t + k].pos[2]);
            for (int i = (int)floorf(x0 - TG.x0); i <= (int)floorf(x1 - TG.x0) && i < TG.nx; i++)
                for (int j = (int)floorf(z0 - TG.z0); j <= (int)floorf(z1 - TG.z0) && j < TG.nz; j++) {
                    if (i < 0 || j < 0)
                        continue;
                    int b = j * TG.nx + i;
                    if (pass == 0)
                        cnt[b + 1]++;
                    else
                        TG.idx[TG.start[b] + cnt[b]++] = t;
                }
        }
        if (pass == 0) {
            TG.start = malloc(sizeof(int) * ((size_t)nb + 1));
            TG.start[0] = 0;
            for (int b = 0; b < nb; b++)
                TG.start[b + 1] = TG.start[b] + cnt[b + 1];
            TG.idx = malloc(sizeof(int) * ((size_t)TG.start[nb] + 1));
            memset(cnt, 0, sizeof(int) * ((size_t)nb + 1));
        }
    }
    free(cnt);
}

static int top_at(float x, float z, float *y)
{
    int i = (int)floorf(x - TG.x0), j = (int)floorf(z - TG.z0);
    if (i < 0 || j < 0 || i >= TG.nx || j >= TG.nz)
        return 0;
    int b = j * TG.nx + i, found = 0;
    for (int k = TG.start[b]; k < TG.start[b + 1]; k++) {
        const V *v = &SM[3 * TG.idx[k]];
        float A[2] = {v[0].pos[0], v[0].pos[2]}, B[2] = {v[1].pos[0], v[1].pos[2]}, C[2] = {v[2].pos[0], v[2].pos[2]};
        float d = (B[1] - C[1]) * (A[0] - C[0]) + (C[0] - B[0]) * (A[1] - C[1]);
        if (fabsf(d) < 1e-9f)
            continue;
        float w0 = ((B[1] - C[1]) * (x - C[0]) + (C[0] - B[0]) * (z - C[1])) / d;
        float w1 = ((C[1] - A[1]) * (x - C[0]) + (A[0] - C[0]) * (z - C[1])) / d;
        float w2 = 1 - w0 - w1;
        if (w0 < -1e-5f || w1 < -1e-5f || w2 < -1e-5f)
            continue;
        float h = w0 * v[0].pos[1] + w1 * v[1].pos[1] + w2 * v[2].pos[1];
        if (!found || h > *y)
            *y = h;
        found = 1;
    }
    return found;
}

/* ---- columns of the solid (1/4 cell), for stilts and the base ---- */
#define CS 0.25f
static int CX, CZ;
static float *colB, *colT, *colOpen;
static unsigned char *colStilt;
static float tref;

static const V *stockV; /* ticket 55: the game's whole mesh (hidden triangles included) */
static int stockN;
static void columns(double *stilt_area, double *stilt_vol, double *base_vol)
{
    CX = (int)((bb[1] - bb[0]) / CS) + 1, CZ = (int)((bb[3] - bb[2]) / CS) + 1;
    size_t n = (size_t)CX * CZ;
    colB = malloc(sizeof(float) * n), colT = malloc(sizeof(float) * n), colOpen = malloc(sizeof(float) * n);
    colStilt = calloc(n, 1);
    for (int j = 0; j < CZ; j++)
        for (int i = 0; i < CX; i++) {
            size_t c = (size_t)j * CX + i;
            float x = bb[0] + (i + 0.5f) * CS, z = bb[2] + (j + 0.5f) * CS, top;
            colB[c] = colT[c] = NAN;
            if (!top_at(x, z, &top))
                continue;
            for (float y = top - 0.05f; y > ymin_all - 0.01f; y -= STEP / 4) {
                float p[3] = {x, y, z};
                if (inside4(p)) {
                    if (colT[c] != colT[c])
                        colT[c] = y;
                    colB[c] = y;
                }
            }
        }
    /* stilts: top-hat of the depth over a disc of radius 1.25 cells */
    const int R = 5;
    float *ero = malloc(sizeof(float) * n);
    for (int j = 0; j < CZ; j++)
        for (int i = 0; i < CX; i++) {
            size_t c = (size_t)j * CX + i;
            float m = NAN;
            if (colB[c] == colB[c])
                for (int dj = -R; dj <= R; dj++)
                    for (int di = -R; di <= R; di++) {
                        int a = i + di, b = j + dj;
                        if (di * di + dj * dj > R * R || a < 0 || b < 0 || a >= CX || b >= CZ)
                            continue;
                        float v = colB[(size_t)b * CX + a];
                        if (v == v && (m != m || -v < m))
                            m = -v; /* depth: deeper is larger; erosion keeps the shallowest */
                    }
            ero[c] = m;
        }
    *stilt_area = *stilt_vol = *base_vol = 0;
    for (int j = 0; j < CZ; j++)
        for (int i = 0; i < CX; i++) {
            size_t c = (size_t)j * CX + i;
            colOpen[c] = NAN;
            if (colB[c] != colB[c])
                continue;
            float m = NAN;
            for (int dj = -R; dj <= R; dj++)
                for (int di = -R; di <= R; di++) {
                    int a = i + di, b = j + dj;
                    if (di * di + dj * dj > R * R || a < 0 || b < 0 || a >= CX || b >= CZ)
                        continue;
                    float v = ero[(size_t)b * CX + a];
                    if (v == v && (m != m || v > m))
                        m = v;
                }
            colOpen[c] = -m; /* the underside of the body around, as a height */
            float th = colOpen[c] - colB[c];
            if (th > 3 * STEP + 1e-3f) {
                colStilt[c] = 1;
                *stilt_area += CS * CS;
                *stilt_vol += CS * CS * th / STEP;
            }
            float thick = colT[c] - colB[c];
            if (thick > tref)
                *base_vol += CS * CS * (thick - tref) / STEP;
        }
    free(ero);
    /* Ticket 55: a stilt column is the game's own when a kept stock side of its cell (the cell behind the
       face) reaches down to the column's underside: the Default View shows that depth (colStilt 2). */
    int gx0 = (int)floorf(bb[0]), gz0 = (int)floorf(bb[2]), gw = (int)ceilf(bb[1]) - gx0 + 1, gd = (int)ceilf(bb[3]) - gz0 + 1;
    float *gfoot = malloc(sizeof(float) * (size_t)(gw * gd));
    for (int k = 0; k < gw * gd; k++)
        gfoot[k] = INFINITY;
    for (int t = 0; t < stockN / 3; t++) {
        const V *v = &stockV[3 * t];
        if (fabsf(v[0].nrm[1]) > 0.3f)
            continue;
        float cx = 0, cz = 0, lo = 1e30f;
        for (int k = 0; k < 3; k++)
            cx += v[k].pos[0] / 3, cz += v[k].pos[2] / 3, lo = fminf(lo, v[k].pos[1]);
        int a = (int)floorf(cx - 0.05f * v[0].nrm[0]) - gx0, b = (int)floorf(cz - 0.05f * v[0].nrm[2]) - gz0;
        if (a >= 0 && b >= 0 && a < gw && b < gd)
            gfoot[b * gw + a] = fminf(gfoot[b * gw + a], lo);
    }
    for (int j = 0; j < CZ; j++)
        for (int i = 0; i < CX; i++) {
            size_t c = (size_t)j * CX + i;
            if (!colStilt[c])
                continue;
            int a = (int)floorf(bb[0] + (i + 0.5f) * CS) - gx0, b = (int)floorf(bb[2] + (j + 0.5f) * CS) - gz0;
            if (a >= 0 && b >= 0 && a < gw && b < gd && gfoot[b * gw + a] <= colB[c] + 0.1f)
                colStilt[c] = 2;
        }
    free(gfoot);
}

static int col_at(float x, float z)
{
    int i = (int)floorf((x - bb[0]) / CS), j = (int)floorf((z - bb[2]) / CS);
    if (i < 0 || j < 0 || i >= CX || j >= CZ)
        return -1;
    return j * CX + i;
}

/* The game's own fringe: per stock +x/+z side column (plane, whole s), the
 * lowest foot; where nothing stands in front of it, its thickness from the top
 * behind. tref = the 75th percentile, in world units. */
static int cmpf(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}
static void fringe_ref(void)
{
    int n = SN / 3, m = 0;
    float *key = malloc(sizeof(float) * 3 * (size_t)n), *th = malloc(sizeof(float) * (size_t)n);
    int nk = 0;
    for (int t = 0; t < n; t++) {
        const V *v = &SM[3 * t];
        float u[3], w[3], g[3];
        for (int k = 0; k < 3; k++)
            u[k] = v[1].pos[k] - v[0].pos[k], w[k] = v[2].pos[k] - v[0].pos[k];
        cross(u, w, g);
        float l = sqrtf(dot(g, g));
        if (l <= 0)
            continue;
        int axis = g[0] * ws / l > 0.95f ? 0 : g[2] * ws / l > 0.95f ? 2 : -1;
        if (axis < 0)
            continue;
        int oth = axis ? 0 : 2;
        float plane = v[0].pos[axis], s = floorf((v[0].pos[oth] + v[1].pos[oth] + v[2].pos[oth]) / 3);
        float foot = fminf(v[0].pos[1], fminf(v[1].pos[1], v[2].pos[1]));
        int k;
        for (k = 0; k < nk; k++)
            if (key[3 * k] == (float)axis && fabsf(key[3 * k + 1] - plane) < 1e-3f && key[3 * k + 2] == s)
                break;
        if (k == nk) {
            key[3 * k] = (float)axis, key[3 * k + 1] = plane, key[3 * k + 2] = s, th[k] = foot;
            nk++;
        } else if (foot < th[k])
            th[k] = foot;
    }
    for (int k = 0; k < nk; k++) {
        int axis = (int)key[3 * k];
        float plane = key[3 * k + 1], s = key[3 * k + 2] + 0.5f, foot = th[k], yf, yb;
        float fx = axis ? s : plane + 0.05f, fz = axis ? plane + 0.05f : s;
        float bx = axis ? s : plane - 0.5f, bz = axis ? plane - 0.5f : s;
        if (top_at(fx, fz, &yf) && yf > foot - 0.01f)
            continue;
        if (!top_at(bx, bz, &yb) || yb < foot)
            continue;
        th[m++] = yb - foot;
    }
    qsort(th, (size_t)m, sizeof(float), cmpf);
    tref = m ? th[(m * 3) / 4] : 4 * STEP;
    free(key), free(th);
}

/* ---- image helpers ---- */
static float zany[W * H], zgeo[W * H], zvis[W * H], ztr[W * H];
static int tany[W * H], tvis[W * H], ttr[W * H];
static uint8_t img[W * H * 3], ref[W * H * 3];
static unsigned char sky[W * H], geo[W * H], fl_bare[W * H], fl_see[W * H], fl_hole[W * H], fl_slit[W * H],
    fl_sliv[W * H], fl_stilt[W * H], fl_fin[W * H], tmpa[W * H], tmpb[W * H];

/* separable square max (dilate=1) or min (erode) filter of half-size r */
static void filt(const unsigned char *in, unsigned char *out, int r, int dilate)
{
    static unsigned char mid[W * H];
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int v = dilate ? 0 : 1;
            for (int d = -r; d <= r; d++) {
                int xx = x + d;
                int s = xx < 0 || xx >= W ? (dilate ? 0 : 1) : in[y * W + xx];
                v = dilate ? (v | s) : (v & s);
            }
            mid[y * W + x] = (unsigned char)v;
        }
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int v = dilate ? 0 : 1;
            for (int d = -r; d <= r; d++) {
                int yy = y + d;
                int s = yy < 0 || yy >= H ? (dilate ? 0 : 1) : mid[yy * W + x];
                v = dilate ? (v | s) : (v & s);
            }
            out[y * W + x] = (unsigned char)v;
        }
}

/* keep only pixels in some fully flagged 2x2 block (edge noise is one pixel wide) */
static long denoise(unsigned char *m)
{
    memset(tmpa, 0, sizeof tmpa);
    for (int y = 0; y + 1 < H; y++)
        for (int x = 0; x + 1 < W; x++)
            if (m[y * W + x] && m[y * W + x + 1] && m[(y + 1) * W + x] && m[(y + 1) * W + x + 1])
                tmpa[y * W + x] = tmpa[y * W + x + 1] = tmpa[(y + 1) * W + x] = tmpa[(y + 1) * W + x + 1] = 1;
    long n = 0;
    for (int i = 0; i < W * H; i++)
        n += (m[i] = tmpa[i]);
    return n;
}

/* drop connected pieces smaller than minpx (renderer seams, texture specks) */
static int comp_stack[W * H];
static long floor_px(unsigned char *m, long minpx)
{
    static unsigned char seen[W * H];
    static int list[W * H];
    memset(seen, 0, sizeof seen);
    long total = 0;
    for (int s0 = 0; s0 < W * H; s0++) {
        if (!m[s0] || seen[s0])
            continue;
        int sp = 0, n = 0;
        comp_stack[sp++] = s0, seen[s0] = 1;
        while (sp) {
            int i = comp_stack[--sp], x = i % W;
            list[n++] = i;
            int nb[4] = {x > 0 ? i - 1 : -1, x < W - 1 ? i + 1 : -1, i - W, i + W};
            for (int k = 0; k < 4; k++)
                if (nb[k] >= 0 && nb[k] < W * H && m[nb[k]] && !seen[nb[k]])
                    seen[nb[k]] = 1, comp_stack[sp++] = nb[k];
        }
        if (n < minpx)
            for (int k = 0; k < n; k++)
                m[list[k]] = 0;
        else
            total += n;
    }
    return total;
}

static float f[3], up[3], right[3], scale, cx0, cy0;

static void raster(int draw_img)
{
    for (int i = 0; i < W * H; i++) {
        zany[i] = zgeo[i] = zvis[i] = ztr[i] = 1e30f;
        tany[i] = tvis[i] = ttr[i] = -1;
        img[3 * i] = 255, img[3 * i + 1] = 225, img[3 * i + 2] = 0;
    }
    for (int t = 0; t < nt; t++) {
        const tri *r = &T[t];
        const V *a = r->v;
        int front = dot(r->on, f) < 0;
        float sx[3], sy[3], sz[3];
        for (int i = 0; i < 3; i++) {
            sx[i] = (dot(a[i].pos, right) - cx0) * scale + W / 2.0f;
            sy[i] = H / 2.0f - (dot(a[i].pos, up) - cy0) * scale;
            sz[i] = dot(a[i].pos, f);
        }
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
                if (z < zany[i] - 1e-4f && !r->helper) /* round 7: the see-into check looks past helpers */
                    zany[i] = z, tany[i] = t;
                if (!front)
                    continue;
                if (z < zgeo[i] - 1e-4f)
                    zgeo[i] = z;
                float tu = b0 * a[0].uv[0] + b1 * a[1].uv[0] + b2 * a[2].uv[0];
                float tv = b0 * a[0].uv[1] + b1 * a[1].uv[1] + b2 * a[2].uv[1];
                /* ticket 75, as ticket 59's checker: the game's sampler wraps (bg111_01's own sides carry u up to 1.9) */
                tu -= floorf(tu), tv -= floorf(tv);
                int ux = (int)floorf(tu * AW), vy = (int)floorf(tv * AH);
                ux = ux < 0 ? 0 : ux >= AW ? AW - 1 : ux, vy = vy < 0 ? 0 : vy >= AH ? AH - 1 : vy;
                const uint8_t *tx = &atlas[4 * ((size_t)vy * AW + ux)];
                if (tx[3] == 0) {
                    if (z < ztr[i] - 1e-4f && !r->helper)
                        ztr[i] = z, ttr[i] = t;
                    continue;
                }
                if (z >= zvis[i] - 1e-4f)
                    continue;
                zvis[i] = z, tvis[i] = t;
                if (draw_img)
                    for (int k = 0; k < 3; k++) {
                        int sh = 16 - 8 * k;
                        float vc = b0 * (float)((a[0].colour >> sh) & 0xff) + b1 * (float)((a[1].colour >> sh) & 0xff) +
                                   b2 * (float)((a[2].colour >> sh) & 0xff);
                        img[3 * i + k] = (uint8_t)fminf(255, (float)tx[k] * vc / 128.0f);
                    }
            }
    }
}

static void world(int i, float z, float p[3])
{
    float sxw = ((float)(i % W) + 0.5f - W / 2.0f) / scale + cx0, syw = (H / 2.0f - ((float)(i / W) + 0.5f)) / scale + cy0;
    for (int k = 0; k < 3; k++)
        p[k] = right[k] * sxw + up[k] * syw + f[k] * z;
}

static uint8_t *read_hide(const char *path, int n)
{
    uint8_t *h = calloc((size_t)n + 1, 1);
    if (!strcmp(path, "-"))
        return h;
    FILE *fp = fopen(path, "r");
    if (!fp) {
        perror(path);
        exit(1);
    }
    int t;
    while (fscanf(fp, "%d", &t) == 1)
        if (t >= 0 && t < n)
            h[t] = 1;
    fclose(fp);
    return h;
}

static void save(const char *path, const uint8_t *im)
{
    FILE *o = fopen(path, "wb");
    fprintf(o, "P6\n%d %d\n255\n", W, H);
    fwrite(im, 1, (size_t)W * H * 3, o);
    fclose(o);
}

/* ---- round 6 checks ---- */

/* Pits: points closed round in plan by the game's own round (off-axis or
 * sloped) sides facing into them, within 12 cells (a round hole through the
 * island). On a grid of 1/4 cell and one step, from the game's mesh alone. */
#define PG 0.25f
static unsigned char *pitm;
static int PX, PZ, PY;
static float py0;
static int round_toward(int res, int hit, float dist)
{
    if (res != -1 || hit < 0 || dist > 12)
        return 0;
    const float *n = T[hit].on;
    float hl = sqrtf(n[0] * n[0] + n[2] * n[2]);
    if (fabsf(n[1]) > 0.6f)
        return 0;
    return fabsf(n[1]) >= 0.15f || (fabsf(n[0]) < 0.97f * hl && fabsf(n[2]) < 0.97f * hl);
}
static int pit_test(const float p[3])
{
    const accel *ac[4] = {&AX, &AX, &AZ, &AZ};
    for (int k = 0; k < 4; k++) {
        int res = ray(ac[k], p, k & 1 ? -1 : 1);
        if (!round_toward(res, last_hit, last_t))
            return 0;
    }
    return 1;
}
static void build_pits(void)
{
    PX = (int)ceilf((bb[1] - bb[0]) / PG) + 1, PZ = (int)ceilf((bb[3] - bb[2]) / PG) + 1;
    py0 = ymin_all, PY = (int)ceilf((ymax_all - ymin_all) / STEP) + 1;
    pitm = calloc((size_t)PX * PZ * PY, 1);
    for (int iy = 0; iy < PY; iy++)
        for (int iz = 0; iz < PZ; iz++)
            for (int ix = 0; ix < PX; ix++) {
                float p[3] = {bb[0] + ((float)ix + 0.5f) * PG, py0 + ((float)iy + 0.5f) * STEP, bb[2] + ((float)iz + 0.5f) * PG};
                pitm[((size_t)iy * PZ + iz) * PX + ix] = (unsigned char)pit_test(p);
            }
}
static int in_pit(const float p[3])
{
    int ix = (int)floorf((p[0] - bb[0]) / PG), iz = (int)floorf((p[2] - bb[2]) / PG), iy = (int)floorf((p[1] - py0) / STEP);
    if (ix < 0 || iz < 0 || iy < 0 || ix >= PX || iz >= PZ || iy >= PY)
        return 0;
    return pitm[((size_t)iy * PZ + iz) * PX + ix];
}
static int cmpi(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* Round 6, per cell (whole cells of the game's top grid), in the turned scene:
 * shallow: sides (of the four, where the neighbour is a step or more lower,
 * or absent) with less than one height step of body under the top's edge;
 * the rim's underside (cells with a side on the outside): rough = the mean
 * underside difference between rim neighbours, in steps; teeth = rim cells
 * deeper or shallower than every rim neighbour (two or more) by a step. */
static double vrough;
static int wpairs, wsteps, pitside;
static int vteeth_g;
static void cell_checks(long *shallow, int *rim, double *rough, int *teeth)
{
    int x0 = (int)floorf(bb[0]), z0 = (int)floorf(bb[2]), nx = (int)ceilf(bb[1]) - x0, nz = (int)ceilf(bb[3]) - z0;
    float *tp = malloc(sizeof(float) * (size_t)nx * nz), *ub = malloc(sizeof(float) * (size_t)nx * nz);
    for (int j = 0; j < nz; j++)
        for (int i = 0; i < nx; i++) {
            float y, cx = (float)(x0 + i) + 0.5f, cz = (float)(z0 + j) + 0.5f;
            tp[j * nx + i] = top_at(cx, cz, &y) ? y : NAN;
            int c = col_at(cx, cz);
            ub[j * nx + i] = c >= 0 ? colB[c] : NAN;
        }
    /* the bottom you see: the lowest point of the turned scene's faces over each cell */
    float *vb = malloc(sizeof(float) * (size_t)nx * nz);
    for (int q = 0; q < nx * nz; q++)
        vb[q] = NAN;
    for (int t = 0; t < nt; t++) {
        const tri *r = &T[t];
        if (r->internal)
            continue;
        float cx = (r->v[0].pos[0] + r->v[1].pos[0] + r->v[2].pos[0]) / 3, cz = (r->v[0].pos[2] + r->v[1].pos[2] + r->v[2].pos[2]) / 3;
        /* a side face sits on the cell edge: move its centre half a hair inward */
        cx -= 0.02f * r->on[0], cz -= 0.02f * r->on[2];
        int i = (int)floorf(cx) - x0, j = (int)floorf(cz) - z0;
        if (i < 0 || j < 0 || i >= nx || j >= nz)
            continue;
        float lo = fminf(r->v[0].pos[1], fminf(r->v[1].pos[1], r->v[2].pos[1]));
        if (!(vb[j * nx + i] <= lo))
            vb[j * nx + i] = lo;
    }
    static const int dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
    *shallow = 0, *rim = 0, *teeth = 0;
    double sum = 0;
    unsigned char *isrim = calloc((size_t)nx * nz, 1);
    for (int j = 0; j < nz; j++)
        for (int i = 0; i < nx; i++) {
            float t = tp[j * nx + i];
            if (t != t)
                continue;
            for (int k = 0; k < 4; k++) {
                int a = i + dx[k], b = j + dz[k];
                float tn = a >= 0 && b >= 0 && a < nx && b < nz ? tp[b * nx + a] : NAN;
                if (tn != tn)
                    isrim[j * nx + i] = 1;
                if (tn == tn && tn > t - STEP + 1e-3f)
                    continue;
                /* the user's check: the side under an open edge is at least one
                 * height step deep; the column under this cell's top reaches down
                 * a step or more (a hair of tolerance for float noise) */
                float u = ub[j * nx + i];
                /* "1": one cell (a one-step slab is what the user saw as no
                 * thickness); the column reading is to an eighth of a step */
                int bad = u == u && t - u < 1.0f - STEP / 8 - 1e-3f;
                /* a side that faces into an enclosed pit is the pit's wall, not the base's */
                float o[3] = {(float)(x0 + i) + 0.5f + 0.7f * (float)dx[k], t - 0.5f * STEP, (float)(z0 + j) + 0.5f + 0.7f * (float)dz[k]};
                if (bad && in_pit(o))
                    bad = 0, pitside++;
                if (bad) {
                    (*shallow)++;
                    if (getenv("SHALLOWDBG"))
                        fprintf(stderr, "shallow cell %d %d side %d top %.2f steps neighbour %.2f under %.2f\n", x0 + i, z0 + j, k, t / STEP, tn / STEP, u / STEP);
                }
            }
        }
    if (getenv("THICKDBG"))
        for (int j = 0; j < nz; j++)
            for (int i = 0; i < nx; i++)
                if (tp[j * nx + i] == tp[j * nx + i] && ub[j * nx + i] == ub[j * nx + i] && tp[j * nx + i] - ub[j * nx + i] < 1.5f * STEP)
                    fprintf(stderr, "thick cell %d %d top %.2f under %.2f\n", x0 + i, z0 + j, tp[j * nx + i] / STEP, ub[j * nx + i] / STEP);
    for (int j = 0; j < nz; j++)
        for (int i = 0; i < nx; i++) {
            if (!isrim[j * nx + i] || ub[j * nx + i] != ub[j * nx + i])
                continue;
            (*rim)++;
            float u = ub[j * nx + i], mn = 1e30f, mx = -1e30f;
            int nn = 0;
            for (int k = 0; k < 4; k++) {
                int a = i + dx[k], b = j + dz[k];
                if (a < 0 || b < 0 || a >= nx || b >= nz || !isrim[b * nx + a] || ub[b * nx + a] != ub[b * nx + a])
                    continue;
                float v = ub[b * nx + a];
                nn++, mn = fminf(mn, v), mx = fmaxf(mx, v);
                if (k == 0 || k == 2) /* each pair once */
                    sum += fabsf(u - v) / STEP;
            }
            if (nn >= 2 && (u < mn - STEP + 1e-3f || u > mx + STEP - 1e-3f))
                (*teeth)++;
        }
    *rough = *rim ? sum / *rim : 0;
    /* the same two on the bottom you see */
    int vrim = 0, vteeth = 0;
    double vsum = 0;
    for (int j = 0; j < nz; j++)
        for (int i = 0; i < nx; i++) {
            if (!isrim[j * nx + i] || vb[j * nx + i] != vb[j * nx + i] || tp[j * nx + i] != tp[j * nx + i])
                continue;
            vrim++;
            float u = vb[j * nx + i], mn = 1e30f, mx = -1e30f;
            int nn = 0;
            for (int k = 0; k < 4; k++) {
                int a = i + dx[k], b = j + dz[k];
                if (a < 0 || b < 0 || a >= nx || b >= nz || !isrim[b * nx + a] || vb[b * nx + a] != vb[b * nx + a] || tp[b * nx + a] != tp[b * nx + a])
                    continue;
                float v = vb[b * nx + a];
                nn++, mn = fminf(mn, v), mx = fmaxf(mx, v);
                if (k == 0 || k == 2)
                    vsum += fabsf(u - v) / STEP;
            }
            if (nn >= 2 && (u < mn - STEP + 1e-3f || u > mx + STEP - 1e-3f))
                vteeth++;
            if (getenv("VBDBG"))
                fprintf(stderr, "vb cell %d %d top %.2f seen bottom %.2f under %.2f\n", x0 + i, z0 + j, tp[j * nx + i] / STEP, u / STEP, ub[j * nx + i] / STEP);
        }
    vrough = vrim ? vsum / vrim : 0, vteeth_g = vteeth;
    /* steps along a straight wall: two cells side by side whose same side is open
     * (one straight outer wall), with the bottom you see a step apart */
    wpairs = 0, wsteps = 0;
    for (int j = 0; j < nz; j++)
        for (int i = 0; i < nx; i++) {
            if (tp[j * nx + i] != tp[j * nx + i] || vb[j * nx + i] != vb[j * nx + i])
                continue;
            for (int k = 0; k < 4; k++) {
                int a = i + dx[k], b = j + dz[k];
                if (a >= 0 && b >= 0 && a < nx && b < nz && tp[b * nx + a] == tp[b * nx + a])
                    continue; /* this side is not open */
                int ai = i + (dx[k] ? 0 : 1), bj = j + (dx[k] ? 1 : 0); /* the next cell along the wall */
                if (ai >= nx || bj >= nz || tp[bj * nx + ai] != tp[bj * nx + ai] || vb[bj * nx + ai] != vb[bj * nx + ai])
                    continue;
                int oa = ai + dx[k], ob = bj + dz[k];
                if (oa >= 0 && ob >= 0 && oa < nx && ob < nz && tp[ob * nx + oa] == tp[ob * nx + oa])
                    continue; /* its same side is not open */
                wpairs++;
                if (fabsf(vb[j * nx + i] - vb[bj * nx + ai]) >= STEP - 1e-3f)
                    wsteps++;
            }
        }
    free(tp), free(ub), free(isrim), free(vb);
}
static unsigned char fl_thin[W * H], fl_pit[W * H], fl_loose[W * H], fl_gap[W * H], tmpr[W * H];

/* ---- round 8: the user's rule (2026-12-07), in the turned scene ----
 *
 * Edge blocks: cells of the game's top grid with a side neighbour that has no
 * top (the outline seen from above). Islands: the cells joined side to side.
 * For each open side of an edge block, at 9 points along it, the bottom of its
 * outward face: from just under the top, going down a sixteenth of a step at a
 * time, as long as a level ray from just outside the side, going in, meets a
 * face turned toward it within one cell (a wall set back or rounded inside the
 * cell counts).
 *
 *   missing   open sides with no outward face under their top
 *   flatbad   open sides whose bottom is anywhere more than an eighth of a step
 *             above the island's lowest bottom (the base): the straight line along
 *             the bottom misses them. flatdev: the sum of their largest gaps, in
 *             steps; flatmax the largest
 *   runbad    straight runs of the outline (open sides in a row on one plane)
 *             whose bottom is not one level; runspread: the sum of max-min
 *   cornbad   corners of an edge block where its two outward faces' bottoms differ
 *             by more than an eighth of a step (the front shorter than the side);
 *             cornsum, cornmax in steps
 *   tri1      side triangles with a diagonal lower edge that nothing on its plane
 *             continues below: a face drawn as one triangle, ending in a point
 *             (the user's yellow triangle). tri1len: their total length, cells
 */
#define R8_NS 9
static float r8_s(int k) { return k == 0 ? 0.03f : k == R8_NS - 1 ? 0.97f : (float)k / (R8_NS - 1); }
static int r8_covered(int axis, int dir, float edge, float s, float y)
{
    float p[3];
    p[axis] = edge + 0.05f * (float)dir, p[1] = y, p[axis ? 0 : 2] = s;
    int r = ray(axis ? &AZ : &AX, p, -dir);
    return r == -1 && last_t < 1.05f;
}
/* Ticket 48: CUTS=FILE (an edits file): its `base X Z K` lines, the user's cuts of the base. An
 * island is then read as runs: cells joined side by side with the same cut (or none), each with
 * its own flat bottom; and a cell's side under a neighbour cut higher is an open side too, read
 * from the neighbour's new underside down. */
static float cut_at(const float *cut, int x0, int z0, int nx, int nz, int i, int j)
{
    (void)x0, (void)z0;
    return cut && i >= 0 && j >= 0 && i < nx && j < nz ? cut[j * nx + i] : NAN;
}
static int same_cut(float a, float b) { return (a != a && b != b) || a == b; }
static void r8_checks(void)
{
    int x0 = (int)floorf(bb[0]), z0 = (int)floorf(bb[2]), nx = (int)ceilf(bb[1]) - x0, nz = (int)ceilf(bb[3]) - z0;
    size_t n = (size_t)nx * (size_t)nz;
    float *tp = malloc(sizeof(float) * n);
    int *isl = malloc(sizeof(int) * n), *stk = malloc(sizeof(int) * n);
    float *cut = NULL;
    if (getenv("CUTS")) {
        FILE *f = fopen(getenv("CUTS"), "r");
        char line[256];
        cut = malloc(sizeof(float) * n);
        for (size_t q = 0; q < n; q++)
            cut[q] = NAN;
        int cx, cz, ck;
        while (f && fgets(line, sizeof line, f))
            if (sscanf(line, "base %d %d %d", &cx, &cz, &ck) == 3 && cx - x0 >= 0 && cz - z0 >= 0 && cx - x0 < nx && cz - z0 < nz)
                cut[(cz - z0) * nx + (cx - x0)] = (float)ck * STEP;
        if (f)
            fclose(f);
    }
    for (int j = 0; j < nz; j++)
        for (int i = 0; i < nx; i++) {
            float y;
            tp[j * nx + i] = top_at((float)(x0 + i) + 0.5f, (float)(z0 + j) + 0.5f, &y) ? y : NAN;
            isl[j * nx + i] = -1;
        }
    static const int dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
    int nisl = 0;
    for (size_t q = 0; q < n; q++) {
        if (tp[q] != tp[q] || isl[q] >= 0)
            continue;
        int sp = 0;
        stk[sp++] = (int)q, isl[q] = nisl;
        while (sp) {
            int c = stk[--sp], i = c % nx, j = c / nx;
            for (int k = 0; k < 4; k++) {
                int a = i + dx[k], b = j + dz[k];
                if (a < 0 || b < 0 || a >= nx || b >= nz || tp[b * nx + a] != tp[b * nx + a] || isl[b * nx + a] >= 0 ||
                    !same_cut(cut_at(cut, x0, z0, nx, nz, i, j), cut_at(cut, x0, z0, nx, nz, a, b)))
                    continue;
                isl[b * nx + a] = nisl, stk[sp++] = b * nx + a;
            }
        }
        nisl++;
    }
    /* bottoms per open side: bot[(cell*4+k)*R8_NS+s], NAN where the side is not open */
    float *bot = malloc(sizeof(float) * n * 4 * R8_NS);
    float *base = malloc(sizeof(float) * ((size_t)nisl + 1));
    for (int q = 0; q < nisl; q++)
        base[q] = INFINITY;
    int missing = 0, sides = 0, pitsides = 0;
    const char *dbg = getenv("R8DBG");
    for (int j = 0; j < nz; j++)
        for (int i = 0; i < nx; i++) {
            size_t c = (size_t)j * nx + i;
            for (int k = 0; k < 4; k++) {
                float *b = &bot[(c * 4 + k) * R8_NS];
                for (int s = 0; s < R8_NS; s++)
                    b[s] = NAN;
                if (tp[c] != tp[c])
                    continue;
                int a = i + dx[k], bz = j + dz[k];
                float under = NAN; /* ticket 48: the side under a neighbour cut higher, read from its new underside */
                if (a >= 0 && bz >= 0 && a < nx && bz < nz && tp[bz * nx + a] == tp[bz * nx + a]) {
                    float cn = cut_at(cut, x0, z0, nx, nz, a, bz), cm = cut_at(cut, x0, z0, nx, nz, i, j);
                    if (cn != cn || (cm == cm && cm >= cn - 1e-3f) || cn >= tp[c] - 1e-3f)
                        continue;
                    under = cn;
                }
                /* a side facing into an enclosed pit is the pit's wall (round 6: purple inside), not the outline */
                int pit = 0;
                for (float dy = 0.5f; dy < 8 && !pit; dy += 1.5f) {
                    float o[3] = {(float)(x0 + i) + 0.5f + 0.7f * (float)dx[k], tp[c] - dy * STEP, (float)(z0 + j) + 0.5f + 0.7f * (float)dz[k]};
                    pit = in_pit(o);
                }
                if (pit) {
                    pitsides++;
                    continue;
                }
                sides++;
                int axis = dx[k] ? 0 : 2, dir = dx[k] ? dx[k] : dz[k];
                float edge = axis ? (float)(z0 + j) + (dir > 0 ? 1.0f : 0.0f) : (float)(x0 + i) + (dir > 0 ? 1.0f : 0.0f);
                float s0 = axis ? (float)(x0 + i) : (float)(z0 + j);
                int have = 0;
                for (int s = 0; s < R8_NS; s++) {
                    float ss = s0 + r8_s(s), ty;
                    float ix = axis ? ss : edge - 0.03f * (float)dir, iz = axis ? edge - 0.03f * (float)dir : ss;
                    if (!top_at(ix, iz, &ty))
                        ty = tp[c];
                    if (under == under)
                        ty = fminf(ty, under);
                    float y = ty - 0.15f * STEP;
                    while (y > ty - 1.5f * STEP && !r8_covered(axis, dir, edge, ss, y))
                        y -= STEP / 16;
                    if (y <= ty - 1.5f * STEP)
                        continue;
                    while (y - STEP / 16 > ymin_all - 0.1f && r8_covered(axis, dir, edge, ss, y - STEP / 16))
                        y -= STEP / 16;
                    b[s] = y, have = 1;
                    if (y < base[isl[c]])
                        base[isl[c]] = y;
                }
                if (!have) {
                    missing++;
                    if (dbg)
                        fprintf(stderr, "r8 missing cell %d %d side %d top %.2f\n", x0 + i, z0 + j, k, tp[c] / STEP);
                }
            }
        }
    int flatbad = 0, runbad = 0, cornbad = 0;
    double flatdev = 0, flatmax = 0, runspread = 0, cornsum = 0, cornmax = 0;
    for (size_t c = 0; c < n; c++)
        for (int k = 0; k < 4; k++) {
            const float *b = &bot[(c * 4 + k) * R8_NS];
            float mx = -1e30f;
            for (int s = 0; s < R8_NS; s++)
                if (b[s] == b[s])
                    mx = fmaxf(mx, b[s] - base[isl[c]]);
            if (mx < -1e29f)
                continue;
            if (mx > STEP / 8) {
                flatbad++, flatdev += mx / STEP, flatmax = fmax(flatmax, mx / STEP);
                if (dbg)
                    fprintf(stderr, "r8 flat cell %d %d side %d %.2f steps above the base %.2f\n", x0 + (int)(c % nx), z0 + (int)(c / nx), k, mx / STEP, base[isl[c]] / STEP);
            }
        }
    /* straight runs: start where the previous cell along the wall has no such open side */
    for (int j = 0; j < nz; j++)
        for (int i = 0; i < nx; i++)
            for (int k = 0; k < 4; k++) {
                int ai = dx[k] ? 0 : 1, aj = dx[k] ? 1 : 0; /* along the wall */
                size_t c = (size_t)j * nx + i;
                if (bot[(c * 4 + k) * R8_NS] != bot[(c * 4 + k) * R8_NS] && bot[(c * 4 + k) * R8_NS + 4] != bot[(c * 4 + k) * R8_NS + 4])
                    continue;
                int pi = i - ai, pj = j - aj;
                int open_prev = 0;
                if (pi >= 0 && pj >= 0 && tp[pj * nx + pi] == tp[pj * nx + pi]) {
                    const float *pb = &bot[(((size_t)pj * nx + pi) * 4 + k) * R8_NS];
                    for (int s = 0; s < R8_NS; s++)
                        open_prev |= pb[s] == pb[s];
                }
                if (open_prev)
                    continue;
                float lo = 1e30f, hi = -1e30f;
                int len = 0;
                for (int ci = i, cj = j; ci < nx && cj < nz && tp[cj * nx + ci] == tp[cj * nx + ci]; ci += ai, cj += aj) {
                    const float *cb = &bot[(((size_t)cj * nx + ci) * 4 + k) * R8_NS];
                    int any = 0;
                    for (int s = 0; s < R8_NS; s++)
                        if (cb[s] == cb[s])
                            any = 1, lo = fminf(lo, cb[s]), hi = fmaxf(hi, cb[s]);
                    if (!any)
                        break;
                    len++;
                }
                if (len && hi - lo > STEP / 8)
                    runbad++, runspread += (hi - lo) / STEP;
            }
    /* corners: an x side and a z side of the same cell, both open, meeting */
    for (size_t c = 0; c < n; c++)
        for (int kx = 0; kx < 2; kx++)
            for (int kz = 2; kz < 4; kz++) {
                const float *bx = &bot[(c * 4 + kx) * R8_NS], *bzp = &bot[(c * 4 + kz) * R8_NS];
                /* the x side runs along z: its corner end is +z (s=8) for kz=2; the z side runs along x: +x end for kx=0 */
                float a = bx[kz == 2 ? R8_NS - 1 : 0], b = bzp[kx == 0 ? R8_NS - 1 : 0];
                if (a != a || b != b)
                    continue;
                float d = fabsf(a - b);
                if (d > STEP / 8) {
                    cornbad++, cornsum += d / STEP, cornmax = fmax(cornmax, d / STEP);
                    if (dbg)
                        fprintf(stderr, "r8 corner cell %d %d sides %d %d bottoms %.2f %.2f\n", x0 + (int)(c % nx), z0 + (int)(c / nx), kx, kz, a / STEP, b / STEP);
                }
            }
    /* single triangles: a side triangle's diagonal lower edge, with nothing on
     * its plane facing the same way just below it */
    int tri1 = 0, tri1base = 0;
    double tri1len = 0;
    for (int t = 0; t < nt; t++) {
        const tri *r = &T[t];
        if (r->internal || r->helper || fabsf(r->on[1]) > 0.3f)
            continue;
        int axis = fabsf(r->on[0]) > 0.95f ? 0 : fabsf(r->on[2]) > 0.95f ? 2 : -1;
        if (axis < 0)
            continue;
        int oth = axis ? 0 : 2, dir = r->on[axis] > 0 ? 1 : -1;
        for (int e = 0; e < 3; e++) {
            const float *A = r->v[e].pos, *B = r->v[(e + 1) % 3].pos, *C = r->v[(e + 2) % 3].pos;
            float ds = B[oth] - A[oth], dy = B[1] - A[1], len = sqrtf(ds * ds + dy * dy);
            if (fabsf(ds) < 0.02f || fabsf(dy) < 0.02f || len < 0.1f)
                continue;
            float ms = (A[oth] + B[oth]) / 2, my = (A[1] + B[1]) / 2, ns2 = -dy / len, ny2 = ds / len;
            if (ns2 * (C[oth] - ms) + ny2 * (C[1] - my) > 0)
                ns2 = -ns2, ny2 = -ny2; /* away from the triangle */
            if (ny2 > -0.05f)
                continue; /* the open side is above: a slope's side, not an end */
            float qs = ms + 0.01f * ns2, qy = my + 0.01f * ny2, p[3];
            p[axis] = A[axis] + 0.02f * (float)dir, p[1] = qy, p[oth] = qs;
            int rr = ray(axis ? &AZ : &AX, p, -dir);
            if (rr == -1 && last_t < 0.05f)
                continue;
            tri1++, tri1len += len;
            /* tri1base: the jagged ends the user's line along the bottom would find: lower edge within a
               step of the base of the island the face's cell belongs to */
            {
                int ci = (int)floorf((axis == 0 ? A[0] - 0.05f * (float)dir : qs) - (float)x0), cj = (int)floorf((axis == 2 ? A[2] - 0.05f * (float)dir : qs) - (float)z0);
                if (ci >= 0 && cj >= 0 && ci < nx && cj < nz && isl[cj * nx + ci] >= 0 && base[isl[cj * nx + ci]] < INFINITY &&
                    fminf(A[1], B[1]) < base[isl[cj * nx + ci]] + STEP)
                    tri1base++;
            }
            if (dbg)
                fprintf(stderr, "r8 tri1 %s plane %c=%.2f s %.2f..%.2f y %.2f..%.2f steps\n", r->src ? "new" : "game", axis ? 'z' : 'x', A[axis],
                        fminf(A[oth], B[oth]), fmaxf(A[oth], B[oth]), fminf(A[1], B[1]) / STEP, fmaxf(A[1], B[1]) / STEP);
        }
    }
    printf("r8 islands %d pitsides %d sides %d missing %d flatbad %d flatdev %.1f flatmax %.2f runbad %d runspread %.1f cornbad %d cornsum %.1f cornmax %.2f tri1 %d tri1len %.2f tri1base %d\n",
           nisl, pitsides, sides, missing, flatbad, flatdev, flatmax, runbad, runspread, cornbad, cornsum, cornmax, tri1, tri1len, tri1base);
    free(tp), free(isl), free(stk), free(bot), free(base), free(cut);
}

int main(int argc, char **argv)
{
    if (argc < 7) {
        fprintf(stderr, "usage: check STOCK.bin ATLAS.rgba NEW0.bin|- NEWT.bin|- HIDE.txt|- OUT [YAWS]\n");
        return 2;
    }
    int ns, n0, nT;
    V *S = load(argv[1], &ns), *N0 = load(argv[3], &n0), *NT = load(argv[4], &nT);
    stockV = S, stockN = ns;
    SM = S, SN = ns;
    atlas = malloc((size_t)AW * AH * 4);
    FILE *af = fopen(argv[2], "rb");
    if (!af || fread(atlas, 4, (size_t)AW * AH, af) != (size_t)AW * AH)
        return 1;
    fclose(af);
    uint8_t *hide = read_hide(argv[5], ns / 3);
    int nfr = 0;
    V *FR = getenv("FRAME") ? load(getenv("FRAME"), &nfr) : NULL;
    const char *out = argv[6];
    int yaws[8], ny = 0;
    for (int i = 7; i < argc && ny < 8; i++)
        yaws[ny++] = atoi(argv[i]);
    if (!ny)
        yaws[0] = 0, yaws[1] = 90, yaws[2] = 180, yaws[3] = 270, ny = 4;

    int wind = 0;
    for (int t = 0; t < ns / 3; t++) {
        const float *A = S[3 * t].pos, *B = S[3 * t + 1].pos, *C = S[3 * t + 2].pos;
        float u[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]}, v[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]}, g[3];
        cross(u, v, g);
        wind += dot(g, S[3 * t].nrm) > 0 ? 1 : -1;
    }
    ws = wind >= 0 ? 1.0f : -1.0f;
    T = malloc(sizeof(tri) * (size_t)((ns + (n0 > nT ? n0 : nT)) / 3 + 1));

    bb[0] = bb[2] = 1e30f, bb[1] = bb[3] = -1e30f, ymin_all = 1e30f, ymax_all = -1e30f;
    const V *all[3] = {S, N0, NT};
    int alln[3] = {ns, n0, nT};
    for (int m = 0; m < 3; m++)
        for (int i = 0; i < alln[m]; i++) {
            const float *p = all[m][i].pos;
            if (m == 0)
                bb[0] = fminf(bb[0], p[0]), bb[1] = fmaxf(bb[1], p[0]), bb[2] = fminf(bb[2], p[2]), bb[3] = fmaxf(bb[3], p[2]);
            ymin_all = fminf(ymin_all, p[1]), ymax_all = fmaxf(ymax_all, p[1]);
        }
    build_tops();
    fringe_ref();

    /* round 6: the pits, from the game's mesh alone */
    nt = 0;
    add(S, ns, 0, NULL);
    build_accel(&AX, 0), build_accel(&AZ, 2);
    build_pits();
    free(AX.start), free(AX.idx), free(AZ.start), free(AZ.idx);

    /* turned views: the solid's columns */
    nt = 0;
    add(S, ns, 0, hide);
    add(NT, nT, 1, NULL);
    build_accel(&AX, 0), build_accel(&AZ, 2);
    mark_internal();
    double sa, sv, bv;
    columns(&sa, &sv, &bv);
    long shallow;
    int rim, teeth;
    double rough;
    cell_checks(&shallow, &rim, &rough, &teeth);
    printf("geom tref %.1f stilt_area %.2f stilt_vol %.1f base_vol %.1f shallow %ld rim %d rough %.2f teeth %d vrough %.2f vteeth %d wall %d wsteps %d\n", tref / STEP, sa, sv, bv,
           shallow, rim, rough, teeth, vrough, vteeth_g, wpairs, wsteps);
    if (getenv("R8PROBE")) { /* R8PROBE=axis,dir,edge,s: coverage down the side */
        int ax, dr; float ed, ss;
        if (sscanf(getenv("R8PROBE"), "%d,%d,%f,%f", &ax, &dr, &ed, &ss) == 4)
            for (float y = ymax_all; y > ymin_all - 0.1f; y -= STEP / 4) {
                float p[3];
                p[ax] = ed + 0.05f * (float)dr, p[1] = y, p[ax ? 0 : 2] = ss;
                int r = ray(ax ? &AZ : &AX, p, -dr);
                fprintf(stderr, "y %.2f res %d t %.3f hit %d src %d int %d on %.2f %.2f %.2f\n", y / STEP, r, last_t, last_hit, last_hit >= 0 ? T[last_hit].src : -1,
                        last_hit >= 0 ? T[last_hit].internal : -1, last_hit >= 0 ? T[last_hit].on[0] : 0, last_hit >= 0 ? T[last_hit].on[1] : 0, last_hit >= 0 ? T[last_hit].on[2] : 0);
            }
    }
    r8_checks();
    if (getenv("R8ONLY"))
        return 0;

    float f0[3] = {-0.612f, -0.5f, -0.612f}, u0[3] = {-0.354f, 0.866f, -0.354f};
    for (int yi = 0; yi < ny; yi++) {
        int yaw = yaws[yi];
        rot_y(f0, (float)yaw, f), rot_y(u0, (float)yaw, up);
        float ca, cp;
        if (getenv("CAM") && sscanf(getenv("CAM"), "%f,%f", &ca, &cp) == 2) {
            /* round 8, pictures only: CAM=A,P, a view from compass angle A (degrees) looking down P degrees
               (negative: from below), on the turned scene (give a yaw other than 0) */
            float a = ca * 3.14159265f / 180, p = cp * 3.14159265f / 180;
            f[0] = -cosf(p) * sinf(a), f[1] = -sinf(p), f[2] = -cosf(p) * cosf(a);
            up[0] = 0, up[1] = 1, up[2] = 0;
            float d = dot(up, f);
            for (int i = 0; i < 3; i++)
                up[i] -= d * f[i];
            float ul = sqrtf(dot(up, up));
            for (int i = 0; i < 3; i++)
                up[i] /= ul;
        }
        float fl = sqrtf(dot(f, f));
        for (int i = 0; i < 3; i++)
            f[i] /= fl;
        cross(f, up, right);
        float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f;
        for (int i = 0; i < ns; i++) {
            float sx = dot(S[i].pos, right), sy = dot(S[i].pos, up);
            x0 = fminf(x0, sx), x1 = fmaxf(x1, sx), y0 = fminf(y0, sy), y1 = fmaxf(y1, sy);
        }
        if (FR) /* round 8: FRAME=NEW.bin, its faces kept in the picture too (the same frame for two variants) */
            for (int i = 0; i < nfr; i++) {
                float sx = dot(FR[i].pos, right), sy = dot(FR[i].pos, up);
                x0 = fminf(x0, sx), x1 = fmaxf(x1, sx), y0 = fminf(y0, sy), y1 = fmaxf(y1, sy);
            }
        scale = fminf((W - 40) / (x1 - x0), (H - 40) / (y1 - y0));
        cx0 = (x0 + x1) / 2, cy0 = (y0 + y1) / 2;
        if (getenv("FOCUS")) { /* ticket 58, pictures only: FOCUS=x,y,z,cells: centred on that point, cells wide */
            float fp[4];
            if (sscanf(getenv("FOCUS"), "%f,%f,%f,%f", &fp[0], &fp[1], &fp[2], &fp[3]) == 4)
                cx0 = dot(fp, right), cy0 = dot(fp, up), scale = W / fp[3];
        }
        float cellpx = scale * 0.7071f;

        long changed = -1;
        if (yaw % 360 == 0) {
            nt = 0;
            add(S, ns, 0, NULL);
            raster(1);
            memcpy(ref, img, sizeof img);
            nt = 0;
            add(S, ns, 0, getenv("HIDE0") ? hide : NULL); /* HIDE0=1: the turned scene at 0 degrees too */
            add(N0, n0, 1, NULL);
            raster(1);
            changed = 0;
            for (int i = 0; i < W * H; i++)
                changed += memcmp(&img[3 * i], &ref[3 * i], 3) != 0;
        } else {
            nt = 0;
            add(S, ns, 0, hide);
            add(NT, nT, 1, NULL);
            raster(1);
        }
        /* the inside test needs this angle's scene */
        free(AX.start), free(AX.idx), free(AZ.start), free(AZ.idx);
        build_accel(&AX, 0), build_accel(&AZ, 2);
        mark_internal();

        memset(fl_bare, 0, sizeof fl_bare), memset(fl_see, 0, sizeof fl_see), memset(fl_stilt, 0, sizeof fl_stilt), memset(fl_fin, 0, sizeof fl_fin);
        memset(fl_thin, 0, sizeof fl_thin), memset(fl_pit, 0, sizeof fl_pit), memset(fl_loose, 0, sizeof fl_loose);
        if (getenv("SKYDBG")) { /* SKYDBG=x,y: the cells a pixel's view ray crosses, with their top and the solid's underside */
            int px, py;
            if (sscanf(getenv("SKYDBG"), "%d,%d", &px, &py) == 2) {
                int i = py * W + px, lastc = -2;
                float ylo = 0, yhi = 0;
                fprintf(stderr, "skydbg %d %d yaw %d tvis %d\n", px, py, yaw, tvis[i]);
                for (float z = -80; z <= 80; z += 0.01f) {
                    float p[3];
                    world(i, z, p);
                    if (p[0] < bb[0] || p[0] > bb[1] || p[2] < bb[2] || p[2] > bb[3])
                        continue;
                    int c = (int)floorf(p[0]) * 1000 + (int)floorf(p[2]);
                    if (c != lastc) {
                        if (lastc != -2) {
                            float ty, cxp = (float)(lastc / 1000) + 0.5f, czp = (float)(lastc % 1000) + 0.5f;
                            int has = top_at(cxp, czp, &ty), cc = col_at(cxp, czp);
                            fprintf(stderr, "  cell %d %d ray y %.2f..%.2f steps top %.2f under %.2f\n", lastc / 1000, lastc % 1000, ylo / STEP, yhi / STEP,
                                    has ? ty / STEP : -99.0, cc >= 0 ? colB[cc] / STEP : -99.0);
                        }
                        lastc = c, ylo = yhi = p[1];
                    }
                    ylo = fminf(ylo, p[1]), yhi = fmaxf(yhi, p[1]);
                }
            }
        }
        if (getenv("PIXDBG")) { /* PIXDBG=x,y,x,y,...: the triangle seen at each pixel */
            const char *q = getenv("PIXDBG");
            int px, py, n;
            while (sscanf(q, "%d,%d%n", &px, &py, &n) == 2) {
                int t = tvis[py * W + px];
                if (t >= 0)
                    fprintf(stderr, "pix %d %d yaw %d tri src %d n %.2f %.2f %.2f v (%.2f %.2f %.2f) (%.2f %.2f %.2f) (%.2f %.2f %.2f) ysteps %.2f..%.2f\n", px, py, yaw, T[t].src, T[t].on[0], T[t].on[1], T[t].on[2],
                            T[t].v[0].pos[0], T[t].v[0].pos[1], T[t].v[0].pos[2], T[t].v[1].pos[0], T[t].v[1].pos[1], T[t].v[1].pos[2], T[t].v[2].pos[0], T[t].v[2].pos[1], T[t].v[2].pos[2],
                            fminf(T[t].v[0].pos[1], fminf(T[t].v[1].pos[1], T[t].v[2].pos[1])) / STEP, fmaxf(T[t].v[0].pos[1], fmaxf(T[t].v[1].pos[1], T[t].v[2].pos[1])) / STEP);
                else
                    fprintf(stderr, "pix %d %d yaw %d sky\n", px, py, yaw);
                for (int w = 0; w < 2; w++) { /* the nearest triangle hit at all (any texel), and the nearest cut-out one */
                    int u = w ? ttr[py * W + px] : tany[py * W + px];
                    if (u >= 0)
                        fprintf(stderr, "   %s src %d n %.2f %.2f %.2f v (%.2f %.2f %.2f) (%.2f %.2f %.2f) (%.2f %.2f %.2f)\n", w ? "cut" : "any", T[u].src, T[u].on[0], T[u].on[1], T[u].on[2],
                                T[u].v[0].pos[0], T[u].v[0].pos[1], T[u].v[0].pos[2], T[u].v[1].pos[0], T[u].v[1].pos[1], T[u].v[1].pos[2], T[u].v[2].pos[0], T[u].v[2].pos[1], T[u].v[2].pos[2]);
                }
                q += n;
                if (*q == ',')
                    q++;
            }
        }
        for (int i = 0; i < W * H; i++) {
            if (tvis[i] < 0 || T[tvis[i]].helper) /* round 7's helpers are no boundary: not judged as one */
                continue;
            const tri *r = &T[tvis[i]];
            float p[3];
            world(i, zvis[i], p);
            /* thin top: a top with less than 1.5 steps of body under it */
            if (r->on[1] > 0.7f) {
                float q[3] = {p[0], p[1] - 1.5f * STEP, p[2]};
                if (!inside(q))
                    fl_thin[i] = 1;
            }
            /* a new face standing in a pit (just in front of it is pit) */
            if (r->src == 1) {
                float q[3] = {p[0] + 0.05f * r->on[0], p[1] + 0.05f * r->on[1], p[2] + 0.05f * r->on[2]};
                if (in_pit(q))
                    fl_pit[i] = 1;
            }
        }
        for (int i = 0; i < W * H; i++) {
            sky[i] = tvis[i] < 0, geo[i] = zgeo[i] < 1e29f;
            float p[3], q[3];
            if (tvis[i] >= 0 && !T[tvis[i]].helper) {
                const tri *r = &T[tvis[i]];
                world(i, zvis[i], p);
                for (int k = 0; k < 3; k++)
                    q[k] = p[k] - OFFN(r) * r->on[k];
                int fin;
                if (!backed(q, r->on, &fin))
                    (fin ? fl_fin : fl_bare)[i] = 1;
                int c = col_at(p[0], p[2]);
                if (c >= 0 && colStilt[c] && p[1] < colOpen[c] - 1e-3f)
                    fl_stilt[i] = colStilt[c];
            }
            if (tany[i] >= 0 && zany[i] < zvis[i] - 1e-4f && dot(T[tany[i]].on, f) >= 0) {
                world(i, zany[i], p);
                for (int k = 0; k < 3; k++)
                    q[k] = p[k] - OFFN(&T[tany[i]]) * T[tany[i]].on[k];
                if (inside(q))
                    fl_see[i] = 1;
            } else if (ttr[i] >= 0 && ztr[i] < zvis[i] - 1e-4f) {
                world(i, ztr[i], p);
                for (int k = 0; k < 3; k++)
                    q[k] = p[k] - OFFN(&T[ttr[i]]) * T[ttr[i]].on[k];
                int c = col_at(p[0], p[2]);
                if (c >= 0 && colB[c] == colB[c] && p[1] > colB[c] + STEP + 1e-3f && inside(q))
                    fl_see[i] = 1;
            }
        }
        if (getenv("PICK")) {
            int px, py;
            sscanf(getenv("PICK"), "%d,%d", &px, &py);
            int i = py * W + px;
            fprintf(stderr, "pick %d,%d yaw %d flags bare %d see %d\n", px, py, yaw, fl_bare[i], fl_see[i]);
            if (tvis[i] >= 0) {
                float p[3], q[3];
                world(i, zvis[i], p);
                const tri *r = &T[tvis[i]];
                for (int k = 0; k < 3; k++)
                    q[k] = p[k] - OFFN(r) * r->on[k];
                fprintf(stderr, "  visible yaw %d: tri %d src %d on %.2f %.2f %.2f at %.3f %.3f %.3f (y %.2f steps):", yaw, tvis[i],
                        r->src, r->on[0], r->on[1], r->on[2], p[0], p[1], p[2], p[1] / STEP);
                const accel *ac[4] = {&AX, &AX, &AZ, &AZ};
                const char *nm[4] = {"+x", "-x", "+z", "-z"};
                for (int k = 0; k < 4; k++) {
                    int res = ray(ac[k], q, k & 1 ? -1 : 1);
                    fprintf(stderr, " %s %d", nm[k], res);
                    if (last_hit >= 0)
                        fprintf(stderr, " (t%d src%d on %.2f,%.2f at %.2f)", last_hit, T[last_hit].src, T[last_hit].on[0],
                                T[last_hit].on[2], last_t);
                }
                int fin;
                fprintf(stderr, " backed %d fin", backed(q, r->on, &fin));
                fprintf(stderr, " %d\n", fin);
            }
            if (tany[i] >= 0) {
                float p[3];
                world(i, zany[i], p);
                const tri *r = &T[tany[i]];
                fprintf(stderr, "  nearest any: tri %d src %d on %.2f %.2f %.2f %s at %.3f %.3f %.3f (y %.2f steps) internal %d\n", tany[i], r->src,
                        r->on[0], r->on[1], r->on[2], dot(r->on, f) < 0 ? "front" : "back", p[0], p[1], p[2], p[1] / STEP, r->internal);
            }
            if (ttr[i] >= 0) {
                float p[3];
                world(i, ztr[i], p);
                const tri *r = &T[ttr[i]];
                int c = col_at(p[0], p[2]);
                fprintf(stderr, "  nearest cut-out: tri %d src %d on %.2f %.2f %.2f at %.3f %.3f %.3f (y %.2f steps) col bottom %.2f\n", ttr[i], r->src,
                        r->on[0], r->on[1], r->on[2], p[0], p[1], p[2], p[1] / STEP, c >= 0 ? colB[c] / STEP : -99);
            }
        }
        long minpx = (long)(cellpx * cellpx / 32);
        denoise(fl_fin), denoise(fl_bare), denoise(fl_see);
        long fins = floor_px(fl_fin, minpx), bare = floor_px(fl_bare, minpx), see = floor_px(fl_see, minpx), stiltpx = 0, stiltg = 0;
        for (int i = 0; i < W * H; i++)
            stiltpx += fl_stilt[i] != 0, stiltg += fl_stilt[i] == 2;
        /* holes: sky not reached from the border */
        memset(fl_hole, 0, sizeof fl_hole);
        {
            int *stack = malloc(sizeof(int) * W * H), sp = 0;
            memset(tmpa, 0, sizeof tmpa);
            for (int x = 0; x < W; x++)
                for (int e = 0; e < 2; e++) {
                    int i = (e ? H - 1 : 0) * W + x;
                    if (sky[i] && !tmpa[i])
                        tmpa[i] = 1, stack[sp++] = i;
                }
            for (int y = 0; y < H; y++)
                for (int e = 0; e < 2; e++) {
                    int i = y * W + (e ? W - 1 : 0);
                    if (sky[i] && !tmpa[i])
                        tmpa[i] = 1, stack[sp++] = i;
                }
            while (sp) {
                int i = stack[--sp], x = i % W, y = i / W;
                int nb[4] = {x > 0 ? i - 1 : -1, x < W - 1 ? i + 1 : -1, y > 0 ? i - W : -1, y < H - 1 ? i + W : -1};
                for (int k = 0; k < 4; k++)
                    if (nb[k] >= 0 && sky[nb[k]] && !tmpa[nb[k]])
                        tmpa[nb[k]] = 1, stack[sp++] = nb[k];
            }
            free(stack);
        }
        memcpy(tmpr, tmpa, sizeof tmpr);
        for (int i = 0; i < W * H; i++)
            fl_hole[i] = sky[i] && !tmpa[i];
        denoise(fl_hole);
        long holes = floor_px(fl_hole, minpx);
        /* Ticket 55: the holes split by where the view ray goes: under a block (it passes below some
         * column's underside inside the map: sky enclosed between hanging parts) or only over tops and
         * through cells with no top (a gap in the map's outline seen from above, as the Default View
         * shows the game's own: the rest). */
        long holeu = 0;
        {
            /* per whole cell: its top (NAN none), and for a cell with none, whether tops stand on both sides
               of it along x and along z within 8 cells (a gap inside the outline: a pit, a courtyard) */
            int gx0 = (int)floorf(bb[0]), gz0 = (int)floorf(bb[2]), gw = (int)ceilf(bb[1]) - gx0, gd = (int)ceilf(bb[3]) - gz0;
            float *ct = malloc(sizeof(float) * (size_t)(gw * gd + 1));
            unsigned char *in = calloc((size_t)(gw * gd + 1), 1);
            for (int b = 0; b < gd; b++)
                for (int a = 0; a < gw; a++) {
                    float ty;
                    ct[b * gw + a] = top_at((float)(gx0 + a) + 0.5f, (float)(gz0 + b) + 0.5f, &ty) ? ty : NAN;
                }
            for (int b = 0; b < gd; b++)
                for (int a = 0; a < gw; a++) {
                    if (ct[b * gw + a] == ct[b * gw + a])
                        continue;
                    int side[4] = {0, 0, 0, 0};
                    for (int k = 1; k <= 8; k++) {
                        side[0] |= a - k >= 0 && ct[b * gw + a - k] == ct[b * gw + a - k];
                        side[1] |= a + k < gw && ct[b * gw + a + k] == ct[b * gw + a + k];
                        side[2] |= b - k >= 0 && ct[(b - k) * gw + a] == ct[(b - k) * gw + a];
                        side[3] |= b + k < gd && ct[(b + k) * gw + a] == ct[(b + k) * gw + a];
                    }
                    in[b * gw + a] = side[0] && side[1] && side[2] && side[3];
                }
            for (int i = 0; i < W * H; i++) {
                if (!fl_hole[i])
                    continue;
                int ev = 0; /* 1 under a block, 2 into a gap inside the outline */
                for (float zz = -80; zz <= 80 && !ev; zz += 0.04f) {
                    float p[3];
                    world(i, zz, p);
                    int a = (int)floorf(p[0]) - gx0, b = (int)floorf(p[2]) - gz0;
                    if (a < 0 || b < 0 || a >= gw || b >= gd)
                        continue;
                    int cc = col_at(p[0], p[2]);
                    if (cc >= 0 && colB[cc] == colB[cc] && p[1] < colB[cc] - 0.05f)
                        ev = 1;
                    else if (in[b * gw + a]) {
                        float mt = -1e30f;
                        const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                        for (int k = 0; k < 4; k++) {
                            int x = a + nb[k][0], z = b + nb[k][1];
                            if (x >= 0 && z >= 0 && x < gw && z < gd && ct[z * gw + x] == ct[z * gw + x])
                                mt = fmaxf(mt, ct[z * gw + x]);
                        }
                        if (p[1] < mt)
                            ev = 2;
                    }
                }
                holeu += ev != 2;
            }
            free(ct), free(in);
        }
        /* slits: closing of the silhouette by a square of half-size 1/8 cell */
        int rc = (int)lroundf(cellpx / 8), ro = (int)lroundf(cellpx / 16);
        if (rc < 1) rc = 1;
        if (ro < 1) ro = 1;
        filt(geo, tmpb, rc, 1);
        filt(tmpb, fl_slit, rc, 0);
        for (int i = 0; i < W * H; i++)
            fl_slit[i] = fl_slit[i] && !geo[i];
        long slits = floor_px(fl_slit, minpx);
        filt(geo, tmpb, ro, 0);
        filt(tmpb, fl_sliv, ro, 1);
        for (int i = 0; i < W * H; i++)
            fl_sliv[i] = geo[i] && !fl_sliv[i];
        long slivers = floor_px(fl_sliv, minpx);
        denoise(fl_thin), denoise(fl_pit);
        long thin = floor_px(fl_thin, minpx), pitpx = floor_px(fl_pit, minpx);
        /* loose: a small piece of the picture (alpha on) apart from the rest,
         * under 3 cells' area, nine tenths of it one flat orientation (a tile
         * floating alone) */
        long loose = 0, nloose = 0;
        {
            int *lab = malloc(sizeof(int) * W * H), *stack = malloc(sizeof(int) * W * H), ncomp = 0;
            for (int i = 0; i < W * H; i++)
                lab[i] = -1;
            for (int i0 = 0; i0 < W * H; i0++) {
                if (sky[i0] || lab[i0] >= 0)
                    continue;
                int sp = 0, n = 0, cnt[6] = {0, 0, 0, 0, 0, 0};
                lab[i0] = ncomp, stack[sp++] = i0;
                long first = 0;
                (void)first;
                while (sp) {
                    int i = stack[--sp], x = i % W, y = i / W;
                    n++;
                    if (tvis[i] >= 0) {
                        const float *o = T[tvis[i]].on;
                        int k = fabsf(o[1]) > 0.7f ? (o[1] > 0 ? 0 : 1) : fabsf(o[0]) > fabsf(o[2]) ? (o[0] > 0 ? 2 : 3) : (o[2] > 0 ? 4 : 5);
                        cnt[k]++;
                    }
                    int nb[4] = {x > 0 ? i - 1 : -1, x < W - 1 ? i + 1 : -1, y > 0 ? i - W : -1, y < H - 1 ? i + W : -1};
                    for (int k = 0; k < 4; k++)
                        if (nb[k] >= 0 && !sky[nb[k]] && lab[nb[k]] < 0)
                            lab[nb[k]] = ncomp, stack[sp++] = nb[k];
                }
                int mx = 0;
                for (int k = 0; k < 6; k++)
                    mx = cnt[k] > mx ? cnt[k] : mx;
                if (n < 3 * cellpx * cellpx && n >= minpx && mx >= 0.9f * (float)n) {
                    loose += n, nloose++;
                    for (int i = 0; i < W * H; i++) /* rare: mark it */
                        if (lab[i] == ncomp)
                            fl_loose[i] = 1;
                }
                ncomp++;
            }
            free(lab), free(stack);
        }
        /* round 7, gaps: small patches of sky in the walls. A sky pixel is a
         * gap if it is in an enclosed sky region smaller than a cell (a pocket),
         * or in a narrow slot: wall within r on both sides across the slot and
         * the wall closing it over (vertical slot), or wall within r above and
         * below (horizontal slot). r is a quarter cell (T34_GAPR cells). */
        long gappx = 0, ngaps = 0;
        memset(fl_gap, 0, sizeof fl_gap);
        {
            float gr = getenv("T34_GAPR") ? (float)atof(getenv("T34_GAPR")) : 0.25f;
            int r = (int)lroundf(cellpx * gr), rc = (int)lroundf(cellpx);
            if (r < 2)
                r = 2;
            /* the walls without their rock points: an opening of the picture by a
             * tenth of a cell, so that sky between the points under a block's foot
             * (round 4's fringe, accepted) is not a slot */
            static unsigned char geoO[W * H];
            int ro2 = (int)lroundf(cellpx / 10);
            if (ro2 < 1)
                ro2 = 1;
            static unsigned char solid[W * H];
            for (int i = 0; i < W * H; i++)
                solid[i] = !sky[i]; /* what shows: cut-out texels are sky */
            filt(solid, tmpb, ro2, 0);
            filt(tmpb, geoO, ro2, 1);
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++) {
                    int i = y * W + x;
                    if (!sky[i])
                        continue;
                    int l = 0, rt = 0, u = 0, dn = 0;
                    for (int d = 1; d <= rc && !l; d++)
                        if (x - d >= 0 && geoO[i - d]) l = d;
                    for (int d = 1; d <= rc && !rt; d++)
                        if (x + d < W && geoO[i + d]) rt = d;
                    for (int d = 1; d <= rc && !u; d++)
                        if (y - d >= 0 && geoO[i - d * W]) u = d;
                    for (int d = 1; d <= rc && !dn; d++)
                        if (y + d < H && geoO[i + d * W]) dn = d;
                    /* the wall met must be solid wall, not a lattice bar: it runs on
                     * for a quarter cell past where it was met */
                    int th = (int)lroundf(cellpx / 4), okl = 0, okr = 0, oku = 0, okd = 0;
                    if (l) {
                        okl = 1;
                        for (int d = l; d < l + th && okl; d++)
                            okl = x - d >= 0 && geoO[i - d];
                    }
                    if (rt) {
                        okr = 1;
                        for (int d = rt; d < rt + th && okr; d++)
                            okr = x + d < W && geoO[i + d];
                    }
                    if (u) {
                        oku = 1;
                        for (int d = u; d < u + th && oku; d++)
                            oku = y - d >= 0 && geoO[i - d * W];
                    }
                    if (dn) {
                        okd = 1;
                        for (int d = dn; d < dn + th && okd; d++)
                            okd = y + d < H && geoO[i + d * W];
                    }
                    /* a slot runs down between its walls: both walls go on below
                     * it (a notch where two feet meet at the outline does not) */
                    int dl = okl, dr = okr;
                    for (int d = 1; d <= th && dl; d++)
                        dl = y + d < H && geoO[i + d * W - l];
                    for (int d = 1; d <= th && dr; d++)
                        dr = y + d < H && geoO[i + d * W + rt];
                    int vslot = dl && dr && l + rt <= 2 * r && oku;
                    int hslot = oku && okd && u + dn <= 2 * r && (okl || okr);
                    if (vslot || hslot)
                        fl_gap[i] = 1;
                    if (getenv("GAPPIX")) {
                        int gx, gy;
                        if (sscanf(getenv("GAPPIX"), "%d,%d", &gx, &gy) == 2 && gx == x && gy == y)
                            fprintf(stderr, "gappix %d %d l %d rt %d u %d dn %d ok %d %d %d %d r %d v %d h %d\n", x, y, l, rt, u, dn, okl, okr, oku, okd, r, vslot, hslot);
                    }
                }
            /* pockets: enclosed sky (fl_hole before denoise is tmpa's complement) under a cell */
            int *stack = malloc(sizeof(int) * W * H);
            static unsigned char seen[W * H];
            memset(seen, 0, sizeof seen);
            for (int i0 = 0; i0 < W * H; i0++) {
                if (!sky[i0] || tmpr[i0] || seen[i0])
                    continue;
                int sp = 0, n = 0, k0 = 0;
                stack[sp++] = i0, seen[i0] = 1;
                static int memb[W * H];
                while (sp) {
                    int i = stack[--sp], x = i % W, y = i / W;
                    memb[n++] = i;
                    int nb[4] = {x > 0 ? i - 1 : -1, x < W - 1 ? i + 1 : -1, y > 0 ? i - W : -1, y < H - 1 ? i + W : -1};
                    for (int k = 0; k < 4; k++)
                        if (nb[k] >= 0 && sky[nb[k]] && !tmpr[nb[k]] && !seen[nb[k]])
                            seen[nb[k]] = 1, stack[sp++] = nb[k];
                }
                (void)k0;
                if (n < cellpx * cellpx)
                    for (int k = 0; k < n; k++)
                        fl_gap[memb[k]] = 1;
            }
            free(stack);
            /* count regions of at least minpx/4 (a gap is small by nature) */
            static unsigned char seen2[W * H];
            memset(seen2, 0, sizeof seen2);
            int *st2 = malloc(sizeof(int) * W * H);
            static int memb2[W * H];
            for (int i0 = 0; i0 < W * H; i0++) {
                if (!fl_gap[i0] || seen2[i0])
                    continue;
                int sp = 0, n = 0, x0 = W, y0 = H, x1 = 0, y1 = 0;
                st2[sp++] = i0, seen2[i0] = 1;
                while (sp) {
                    int i = st2[--sp], x = i % W, y = i / W;
                    memb2[n++] = i;
                    x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
                    for (int dy = -1; dy <= 1; dy++)
                        for (int dx = -1; dx <= 1; dx++) {
                            int xx = x + dx, yy = y + dy;
                            if (xx < 0 || yy < 0 || xx >= W || yy >= H)
                                continue;
                            int j = yy * W + xx;
                            if (fl_gap[j] && !seen2[j])
                                seen2[j] = 1, st2[sp++] = j;
                        }
                }
                if (n >= minpx / 4) {
                    gappx += n, ngaps++;
                    if (getenv("GAPDBG")) {
                        /* the member nearest the box centre that shows sky */
                        int best = memb2[0];
                        long bd = 1L << 60;
                        for (int k = 0; k < n; k++) {
                            int q = memb2[k], qx = q % W, qy = q / W;
                            long dd = (long)(2 * qx - x0 - x1) * (2 * qx - x0 - x1) + (long)(2 * qy - y0 - y1) * (2 * qy - y0 - y1);
                            if (sky[q] && dd < bd)
                                bd = dd, best = q;
                        }
                        /* the first cell the ray passes inside of, by the solid's reading */
                        int hitc = -1;
                        float hy = 0, ht = 0, hb = 0, hz = 0;
                        for (float z = -80; z <= 80 && hitc < 0; z += 0.01f) {
                            float p[3];
                            world(best, z, p);
                            if (p[0] < bb[0] || p[0] > bb[1] || p[2] < bb[2] || p[2] > bb[3])
                                continue;
                            float ty;
                            int cc = col_at(p[0], p[2]);
                            if (top_at(p[0], p[2], &ty) && cc >= 0 && colB[cc] == colB[cc] && p[1] < ty - 1e-3f && p[1] > colB[cc] + 1e-3f)
                                hitc = (int)floorf(p[0]) * 1000 + (int)floorf(p[2]), hy = p[1], ht = ty, hb = colB[cc], hz = z;
                        }
                        (void)hz;
                        fprintf(stderr, "gap yaw %d px %d box %d %d %d %d at %d %d", yaw, n, x0, y0, x1 + 1, y1 + 1, best % W, best / W);
                        if (hitc >= 0)
                            fprintf(stderr, " inside cell %d %d at %.2f steps (top %.2f under %.2f: %.2f above the underside)\n", hitc / 1000, hitc % 1000, hy / STEP, ht / STEP, hb / STEP, (hy - hb) / STEP);
                        else {
                            /* the block the ray passes nearest under (by how far below its underside), and empty cells passed below the tops round them */
                            int uc = -1, ec = 0;
                            float ud = 1e30f;
                            for (float z = -80; z <= 80; z += 0.01f) {
                                float p[3];
                                world(best, z, p);
                                if (p[0] < bb[0] || p[0] > bb[1] || p[2] < bb[2] || p[2] > bb[3])
                                    continue;
                                float ty;
                                int cc = col_at(p[0], p[2]);
                                if (top_at(p[0], p[2], &ty) && cc >= 0 && colB[cc] == colB[cc] && p[1] <= colB[cc] && colB[cc] - p[1] < ud)
                                    ud = colB[cc] - p[1], uc = (int)floorf(p[0]) * 1000 + (int)floorf(p[2]);
                                if (!top_at(p[0], p[2], &ty))
                                    ec++;
                            }
                            if (uc >= 0)
                                fprintf(stderr, " inside no block; passes %.2f steps under cell %d %d's underside; %.2f of its path over empty cells\n", ud / STEP, uc / 1000, uc % 1000, ec * 0.01);
                            else
                                fprintf(stderr, " inside no block; under none\n");
                        }
                    }
                } else
                    for (int k = 0; k < n; k++)
                        fl_gap[memb2[k]] = 0;
            }
            free(st2);
        }
        /* jaggedness of the bottom outline: per picture column the lowest
         * pixel of the outline, against its running median over two cells;
         * the area between, in pixels */
        long jag = 0;
        {
            int *yb = malloc(sizeof(int) * W), win = (int)lroundf(cellpx), buf[4096];
            for (int x = 0; x < W; x++) {
                yb[x] = -1;
                for (int y = H - 1; y >= 0; y--)
                    if (geo[y * W + x]) {
                        yb[x] = y;
                        break;
                    }
            }
            for (int x = 0; x < W; x++) {
                if (yb[x] < 0)
                    continue;
                int m = 0;
                for (int k = x - win; k <= x + win && m < 4096; k++)
                    if (k >= 0 && k < W && yb[k] >= 0)
                        buf[m++] = yb[k];
                qsort(buf, (size_t)m, sizeof buf[0], cmpi);
                jag += labs((long)(yb[x] - buf[m / 2]));
            }
            free(yb);
        }
        printf("yaw %d fins %ld bare %ld seeinto %ld holes %ld slits %ld slivers %ld stiltpx %ld changed %ld thin %ld loose %ld nloose %ld pit %ld jag %ld cellpx %.1f gaps %ld gappx %ld holeu %ld stiltg %ld\n", yaw,
               fins, bare, see, holes, slits, slivers, stiltpx, changed, thin, loose, nloose, pitpx, jag, cellpx, ngaps, gappx, holeu, stiltg);
        /* Ticket 58 (pictures only). SOLID=FILE (lines "x z top foot", steps; the cell's corner): the solid each
         * cell should be, from its top down to its foot. OUT-YAW-sky.ppm: the plain render with each sky pixel
         * (cut-out texels are sky) coloured by its view ray: red where the ray passes through some cell's solid
         * more than SKYTOL steps (default 1: the bottom row of rock points) above its foot, light blue where it
         * passes only past, under or between the solids; faces the checker calls bare (nothing closed behind
         * them) tinted red too (SKYBARE=0: not). CELLS=1: OUT-YAW.cells, per pixel two int16 (the hit point's
         * cell x, z; -32768 for sky) and one byte (1 if a top), and the camera on stdout. */
        if (getenv("CELLS")) {
            char cp[1024];
            snprintf(cp, sizeof cp, "%s-%d.cells", out, yaw);
            FILE *fo = fopen(cp, "wb");
            for (int i = 0; i < W * H; i++) {
                int16_t xz[2] = {-32768, -32768};
                uint8_t top = 0;
                if (tvis[i] >= 0) {
                    float p[3];
                    world(i, zvis[i], p);
                    xz[0] = (int16_t)floorf(p[0] - 0.01f * T[tvis[i]].on[0]), xz[1] = (int16_t)floorf(p[2] - 0.01f * T[tvis[i]].on[2]);
                    top = T[tvis[i]].on[1] > 0.7f;
                }
                fwrite(xz, 2, 2, fo), fwrite(&top, 1, 1, fo);
            }
            fclose(fo);
            printf("cam yaw %d right %.6f %.6f %.6f up %.6f %.6f %.6f f %.6f %.6f %.6f scale %.6f cx0 %.6f cy0 %.6f\n", yaw, right[0], right[1], right[2], up[0], up[1],
                   up[2], f[0], f[1], f[2], scale, cx0, cy0);
        }
        if (getenv("SOLID")) {
            static int sx0, sz0, sw, sd, loaded;
            static float *stop, *sfoot;
            float tol = (getenv("SKYTOL") ? (float)atof(getenv("SKYTOL")) : 1.0f) * STEP;
            if (!loaded) {
                loaded = 1;
                FILE *sf = fopen(getenv("SOLID"), "r");
                int x, z, n = 0, cap = 4096, *xs = malloc(sizeof(int) * cap), *zs = malloc(sizeof(int) * cap);
                float tp, ft, *ts = malloc(sizeof(float) * cap), *fs = malloc(sizeof(float) * cap);
                int x1 = -100000, z1 = -100000;
                sx0 = sz0 = 100000;
                while (sf && fscanf(sf, "%d %d %f %f", &x, &z, &tp, &ft) == 4 && n < cap) {
                    xs[n] = x, zs[n] = z, ts[n] = tp * STEP, fs[n] = ft * STEP, n++;
                    if (x < sx0) sx0 = x;
                    if (z < sz0) sz0 = z;
                    if (x > x1) x1 = x;
                    if (z > z1) z1 = z;
                }
                if (sf) fclose(sf);
                sw = n ? x1 - sx0 + 1 : 1, sd = n ? z1 - sz0 + 1 : 1;
                stop = malloc(sizeof(float) * (size_t)(sw * sd)), sfoot = malloc(sizeof(float) * (size_t)(sw * sd));
                for (int k = 0; k < sw * sd; k++)
                    stop[k] = sfoot[k] = NAN;
                for (int k = 0; k < n; k++)
                    stop[(zs[k] - sz0) * sw + xs[k] - sx0] = ts[k], sfoot[(zs[k] - sz0) * sw + xs[k] - sx0] = fs[k];
                free(xs), free(zs), free(ts), free(fs);
            }
            float ylo = 1e30f, yhi = -1e30f;
            for (int k = 0; k < sw * sd; k++)
                if (stop[k] == stop[k])
                    ylo = fminf(ylo, sfoot[k] + tol), yhi = fmaxf(yhi, stop[k]);
            static uint8_t sim[W * H * 3];
            memcpy(sim, img, sizeof sim);
            long past = 0, thru = 0, bare_n = 0;
            int skybare = !getenv("SKYBARE") || atoi(getenv("SKYBARE"));
            for (int i = 0; i < W * H; i++) {
                if (!sky[i]) {
                    if (skybare && fl_bare[i]) {
                        bare_n++;
                        for (int k = 0; k < 3; k++)
                            sim[3 * i + k] = (uint8_t)(0.35f * sim[3 * i + k] + 0.65f * (k ? 0 : 230));
                    }
                    continue;
                }
                float p0[3];
                world(i, 0, p0);
                /* y = p0.y + f.y * z: the z range where the ray is within the solids' heights */
                float za = (yhi - p0[1]) / f[1], zb = (ylo - p0[1]) / f[1];
                if (za > zb) { float q = za; za = zb; zb = q; }
                /* through: the ray's path inside the solids is at least SKYLEN cells long (default 0.35), so a ray
                   grazing a cell's corner (a rounded tower, which the square cell overstates) is not counted */
                float edge = getenv("SKYEDGE") ? (float)atof(getenv("SKYEDGE")) : 0.25f;
                int hit = 0, in = 0, need = (int)ceilf((getenv("SKYLEN") ? (float)atof(getenv("SKYLEN")) : 0.35f) / 0.03f);
                for (float zz = za; zz <= zb && !hit; zz += 0.03f) {
                    float p[3];
                    world(i, zz, p);
                    int a = (int)floorf(p[0]) - sx0, b = (int)floorf(p[2]) - sz0;
                    if (a < 0 || b < 0 || a >= sw || b >= sd)
                        continue;
                    float tp = stop[b * sw + a];
                    if (tp != tp || p[1] >= tp - 0.05f || p[1] <= sfoot[b * sw + a] + tol)
                        continue;
                    /* SKYEDGE (default 0.25 cell): a side with no solid beyond it at that height is drawn that much inside,
                       for the game's rounded corners (off-axis sides) */
                    float fx = p[0] - floorf(p[0]), fz = p[2] - floorf(p[2]);
                    int ox = fx < edge ? -1 : fx > 1 - edge ? 1 : 0, oz = fz < edge ? -1 : fz > 1 - edge ? 1 : 0;
#define SOLID_AT(A, B) ((A) >= 0 && (B) >= 0 && (A) < sw && (B) < sd && stop[(B) * sw + (A)] > p[1] && sfoot[(B) * sw + (A)] < p[1])
                    if ((ox && !SOLID_AT(a + ox, b)) || (oz && !SOLID_AT(a, b + oz)) || (ox && oz && !SOLID_AT(a + ox, b + oz)))
                        continue;
                    hit = ++in >= need;
                }
                static const uint8_t red[3] = {230, 0, 0}, blue[3] = {150, 200, 255};
                memcpy(&sim[3 * i], hit ? red : blue, 3);
                thru += hit, past += !hit;
            }
            char cp[1024];
            snprintf(cp, sizeof cp, "%s-%d-sky.ppm", out, yaw);
            save(cp, sim);
            printf("skyclass yaw %d past %ld through %ld bare %ld\n", yaw, past, thru, bare_n);
        }
        if (getenv("CLEAN")) { /* CLEAN=1: also the plain render, OUT-YAW-clean.ppm */
            char cp[1024];
            snprintf(cp, sizeof cp, "%s-%d-clean.ppm", out, yaw);
            save(cp, img);
        }
        if (getenv("NOIMG")) /* round 8: numbers only */
            continue;
        /* overlay (GAPONLY=1: the gaps alone, in magenta) */
        int gaponly = getenv("GAPONLY") != NULL;
        for (int i = 0; i < W * H; i++) {
            int c[3] = {-1, 0, 0};
            if (fl_bare[i]) c[0] = 255, c[1] = 0, c[2] = 0;
            else if (fl_see[i]) c[0] = 230, c[1] = 0, c[2] = 230;
            else if (fl_fin[i]) c[0] = 120, c[1] = 60, c[2] = 0;
            else if (fl_stilt[i]) c[0] = 255, c[1] = 130, c[2] = 0;
            else if (fl_sliv[i]) c[0] = 0, c[1] = 200, c[2] = 0;
            else if (fl_slit[i]) c[0] = 0, c[1] = 60, c[2] = 255;
            else if (fl_hole[i]) c[0] = 0, c[1] = 220, c[2] = 220;
            else if (fl_pit[i]) c[0] = 255, c[1] = 255, c[2] = 255;
            else if (fl_loose[i]) c[0] = 0, c[1] = 0, c[2] = 0;
            else if (fl_gap[i]) c[0] = 255, c[1] = 0, c[2] = 255;
            else if (fl_thin[i]) c[0] = 140, c[1] = 0, c[2] = 255;
            if (gaponly)
                c[0] = fl_gap[i] ? 255 : -1, c[1] = 0, c[2] = fl_gap[i] ? 255 : 0;
            if (c[0] >= 0)
                for (int k = 0; k < 3; k++)
                    img[3 * i + k] = (uint8_t)(0.35f * img[3 * i + k] + 0.65f * c[k]);
        }
        char path[1024];
        snprintf(path, sizeof path, "%s-%d.ppm", out, yaw);
        save(path, img);
        /* OUT-YAW.flags: one byte a pixel, bit 0 bare, 1 seeinto, 2 holes, 3 slits, 4 slivers, 5 stilts, 6 fins */
        snprintf(path, sizeof path, "%s-%d.flags", out, yaw);
        FILE *fo = fopen(path, "wb");
        for (int i = 0; i < W * H; i++)
            tmpa[i] = (unsigned char)(fl_bare[i] | fl_see[i] << 1 | fl_hole[i] << 2 | fl_slit[i] << 3 | fl_sliv[i] << 4 |
                                      fl_stilt[i] << 5 | fl_fin[i] << 6);
        fwrite(tmpa, 1, W * H, fo);
        /* round 6: a second byte a pixel, bit 0 thin top, 1 pit face, 2 loose piece */
        for (int i = 0; i < W * H; i++)
            tmpa[i] = (unsigned char)(fl_thin[i] | fl_pit[i] << 1 | fl_loose[i] << 2 | fl_gap[i] << 3);
        fwrite(tmpa, 1, W * H, fo);
        fclose(fo);
    }
    return 0;
}
