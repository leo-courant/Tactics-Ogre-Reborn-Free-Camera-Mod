/* Hidden Sides: building the faces a battle map lacks (ADR 0003).
 *
 * The maps hold only the faces the Default View sees: tops, and side faces
 * pointing +x or +z. Wherever the top surface drops on its -x or -z side, this
 * builds the face that closes the solid there, from the lower top (or the
 * ground) up to the higher one. Because it works from the top surface itself,
 * one rule covers step risers, cliffs, the map's outer edges, castle backs and
 * the walls under the back slope of a roof.
 *
 * How, for one axis a (x or z; s is the other horizontal axis):
 *  1. Candidate planes are the a-values where a top triangle has an edge
 *     running along s: the top surface can only break there.
 *  2. Along each plane, s is cut wherever a top triangle crosses it and at
 *     every whole cell. Over each stretch the top on either side is a straight
 *     line: U (the solid, on the +a side) and L (its -a neighbour, or the
 *     ground). Where U is above L the solid needs a face.
 *  3. The face is cut into pieces at every whole height step, because the
 *     map's side faces are painted one cell by one step per atlas tile.
 *  4. Each piece borrows the texture of the face that closes the same solid on
 *     the other side: the nearest existing +a face beyond the plane that covers
 *     the piece's centre. Its UVs are taken at the same (s, height), so the
 *     pattern runs on unbroken from tile to tile (seen from behind it reads
 *     mirrored, as the far side of the same solid). Its colours are a blend of
 *     that face's vertex colours, refreshed every frame.
 *  5. The new faces point -a. Back-face culling hides them from the stock
 *     camera, so the Default View is unchanged.
 */

#include <math.h>
#ifdef HS_DEBUG
#include <stdio.h>
#endif
#include <stdlib.h>
#include <string.h>

#include "hidden_sides.h"

#define STEP 0.40824829f /* one height step: 1/sqrt(6) world units */
#define UP_MIN 0.3f      /* a triangle with normal y above this is part of the top surface */
#define SIDE_MIN 0.95f   /* a side face points within ~18 degrees of an axis */
#define EPS_PLANE 1e-3f  /* how far either side of a plane the tops are read */
#define MIN_DROP 0.01f   /* smaller drops are rounding, not a missing face */

typedef struct {
    float x0, z0;  /* grid origin */
    int w, d;      /* cells */
    int *start;    /* w*d+1 offsets into idx */
    int *idx;      /* triangle numbers */
} grid;

/* Side faces bucketed by whole s, for one direction. */
typedef struct {
    float s0;
    int n;
    int *start;
    int *idx;
} strip;

typedef struct {
    const hs_vertex *v;
    int tris;
    float ground;
    grid tops;
    strip side[2][2]; /* [axis 0=x 1=z][0 = +a, 1 = -a] */
    int winding;      /* +1 if the game's front faces wind counter-clockwise about their normal */
    /* output under construction */
    hs_vertex *ov;
    hs_colour_src *ocs;
    uint32_t *osrc;
    int on, ocap;
    hs_stats st;
    int oom;
} ctx;

static const float *P(const ctx *c, int t, int i) { return c->v[3 * t + i].pos; }
static const float *N(const ctx *c, int t) { return c->v[3 * t].nrm; }

/* ---- 2D helpers ---- */

/* Barycentric coordinates of q in triangle (a, b, c); returns 0 if degenerate. */
static int bary(const float a[2], const float b[2], const float c[2], const float q[2], float w[3])
{
    float d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1]);
    if (fabsf(d) < 1e-9f)
        return 0;
    w[0] = ((b[1] - c[1]) * (q[0] - c[0]) + (c[0] - b[0]) * (q[1] - c[1])) / d;
    w[1] = ((c[1] - a[1]) * (q[0] - c[0]) + (a[0] - c[0]) * (q[1] - c[1])) / d;
    w[2] = 1.0f - w[0] - w[1];
    return 1;
}

static int inside(const float w[3]) { return w[0] >= -1e-5f && w[1] >= -1e-5f && w[2] >= -1e-5f; }

/* ---- buckets ---- */

static int build_grid(ctx *c, const int *list, int n)
{
    float x0 = 1e30f, z0 = 1e30f, x1 = -1e30f, z1 = -1e30f;
    for (int i = 0; i < 3 * c->tris; i++) {
        const float *p = c->v[i].pos;
        x0 = fminf(x0, p[0]), x1 = fmaxf(x1, p[0]);
        z0 = fminf(z0, p[2]), z1 = fmaxf(z1, p[2]);
    }
    grid *g = &c->tops;
    g->x0 = floorf(x0), g->z0 = floorf(z0);
    g->w = (int)ceilf(x1 - g->x0) + 1, g->d = (int)ceilf(z1 - g->z0) + 1;
    if (g->w < 1 || g->d < 1 || g->w > 4096 || g->d > 4096 || (long)g->w * g->d > 1 << 20)
        return -1;
    int cells = g->w * g->d;
    g->start = calloc((size_t)cells + 1, sizeof(int));
    if (!g->start)
        return -1;
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) {
            for (int i = 0, sum = 0; i <= cells; i++) {
                int k = g->start[i];
                g->start[i] = sum;
                sum += k;
            }
            g->idx = malloc(sizeof(int) * (size_t)(g->start[cells] + 1));
            if (!g->idx)
                return -1;
        }
        int *fill = NULL;
        if (pass == 1 && !(fill = calloc((size_t)cells, sizeof(int))))
            return -1;
        for (int k = 0; k < n; k++) {
            int t = list[k];
            float bx0 = 1e30f, bx1 = -1e30f, bz0 = 1e30f, bz1 = -1e30f;
            for (int i = 0; i < 3; i++) {
                bx0 = fminf(bx0, P(c, t, i)[0]), bx1 = fmaxf(bx1, P(c, t, i)[0]);
                bz0 = fminf(bz0, P(c, t, i)[2]), bz1 = fmaxf(bz1, P(c, t, i)[2]);
            }
            int cx0 = (int)floorf(bx0 - 1e-4f - g->x0), cx1 = (int)floorf(bx1 + 1e-4f - g->x0);
            int cz0 = (int)floorf(bz0 - 1e-4f - g->z0), cz1 = (int)floorf(bz1 + 1e-4f - g->z0);
            if (cx0 < 0) cx0 = 0;
            if (cz0 < 0) cz0 = 0;
            if (cx1 >= g->w) cx1 = g->w - 1;
            if (cz1 >= g->d) cz1 = g->d - 1;
            for (int z = cz0; z <= cz1; z++)
                for (int x = cx0; x <= cx1; x++) {
                    int cell = z * g->w + x;
                    if (pass == 0)
                        g->start[cell]++;
                    else
                        g->idx[g->start[cell] + fill[cell]++] = t;
                }
        }
        free(fill);
    }
    return 0;
}

static int build_strip(ctx *c, strip *st, int axis, int sign)
{
    int sa = axis == 0 ? 2 : 0;
    float s0 = 1e30f, s1 = -1e30f;
    for (int i = 0; i < 3 * c->tris; i++)
        s0 = fminf(s0, c->v[i].pos[sa]), s1 = fmaxf(s1, c->v[i].pos[sa]);
    st->s0 = floorf(s0);
    st->n = (int)ceilf(s1 - st->s0) + 1;
    if (st->n < 1 || st->n > 4096)
        return -1;
    st->start = calloc((size_t)st->n + 1, sizeof(int));
    int *fill = calloc((size_t)st->n, sizeof(int));
    if (!st->start || !fill) {
        free(fill);
        return -1;
    }
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) {
            for (int i = 0, sum = 0; i <= st->n; i++) {
                int k = st->start[i];
                st->start[i] = sum;
                sum += k;
            }
            if (!(st->idx = malloc(sizeof(int) * (size_t)(st->start[st->n] + 1)))) {
                free(fill);
                return -1;
            }
        }
        for (int t = 0; t < c->tris; t++) {
            const float *n = N(c, t);
            if (n[axis] * (float)sign < SIDE_MIN)
                continue;
            float b0 = 1e30f, b1 = -1e30f;
            for (int i = 0; i < 3; i++)
                b0 = fminf(b0, P(c, t, i)[sa]), b1 = fmaxf(b1, P(c, t, i)[sa]);
            int k0 = (int)floorf(b0 - 1e-4f - st->s0), k1 = (int)floorf(b1 + 1e-4f - st->s0);
            if (k0 < 0) k0 = 0;
            if (k1 >= st->n) k1 = st->n - 1;
            for (int k = k0; k <= k1; k++) {
                if (pass == 0)
                    st->start[k]++;
                else
                    st->idx[st->start[k] + fill[k]++] = t;
            }
        }
    }
    free(fill);
    return 0;
}

/* ---- queries ---- */

/* Height of the top surface at (x, z): the highest top triangle over it. */
static int top_at(const ctx *c, float x, float z, float *y)
{
    const grid *g = &c->tops;
    int cx = (int)floorf(x - g->x0), cz = (int)floorf(z - g->z0);
    if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->d)
        return 0;
    int cell = cz * g->w + cx, found = 0;
    float q[2] = {x, z}, best = -1e30f;
    for (int k = g->start[cell]; k < g->start[cell + 1]; k++) {
        int t = g->idx[k];
        float a[2] = {P(c, t, 0)[0], P(c, t, 0)[2]}, b[2] = {P(c, t, 1)[0], P(c, t, 1)[2]},
              d[2] = {P(c, t, 2)[0], P(c, t, 2)[2]}, w[3];
        if (!bary(a, b, d, q, w) || !inside(w))
            continue;
        float h = w[0] * P(c, t, 0)[1] + w[1] * P(c, t, 1)[1] + w[2] * P(c, t, 2)[1];
        if (h > best)
            best = h;
        found = 1;
    }
    *y = best;
    return found;
}

/* The side face pointing (axis, sign) that contains (s, y), searched among
 * planes with a-value beyond `beyond` (in the direction of sign; any plane if
 * want_plane is NaN), else the one at exactly want_plane. Returns the triangle,
 * or -1; *w gets the barycentric coordinates of (s, y) in it. */
static int side_at(const ctx *c, int axis, int sign, float s, float y, float beyond, float want_plane, float w[3])
{
    const strip *st = &c->side[axis ? 1 : 0][sign > 0 ? 0 : 1];
    int sa = axis == 0 ? 2 : 0;
    int k = (int)floorf(s - st->s0);
    if (k < 0 || k >= st->n)
        return -1;
    int best = -1;
    float best_a = 0, q[2] = {s, y};
    for (int i = st->start[k]; i < st->start[k + 1]; i++) {
        int t = st->idx[i];
        float pa = P(c, t, 0)[axis];
        if (want_plane == want_plane) { /* not NaN: exact plane */
            if (fabsf(pa - want_plane) > EPS_PLANE)
                continue;
        } else if (pa <= beyond + EPS_PLANE) {
            continue;
        }
        if (best >= 0 && pa >= best_a)
            continue;
        float a[2] = {P(c, t, 0)[sa], P(c, t, 0)[1]}, b[2] = {P(c, t, 1)[sa], P(c, t, 1)[1]},
              d[2] = {P(c, t, 2)[sa], P(c, t, 2)[1]}, ww[3];
        if (!bary(a, b, d, q, ww) || !inside(ww))
            continue;
        best = t, best_a = pa;
        memcpy(w, ww, sizeof ww);
    }
    return best;
}

/* The nearest existing side face pointing (axis, +1) to (plane, s, y): the
 * texture of last resort, for pieces whose solid has no face on the far side. */
static int nearest_side(const ctx *c, int axis, float plane, float s, float y)
{
    const strip *st = &c->side[axis ? 1 : 0][0];
    int sa = axis == 0 ? 2 : 0;
    int best = -1;
    float best_d = 1e30f;
    for (int ring = 0; ring < st->n && best < 0; ring++) {
        for (int dir = -1; dir <= 1; dir += 2) {
            int k = (int)floorf(s - st->s0) + dir * ring;
            if (k < 0 || k >= st->n || (ring == 0 && dir > 0))
                continue;
            for (int i = st->start[k]; i < st->start[k + 1]; i++) {
                int t = st->idx[i];
                float cs = 0, cy = 0;
                for (int j = 0; j < 3; j++)
                    cs += P(c, t, j)[sa] / 3, cy += P(c, t, j)[1] / 3;
                float da = P(c, t, 0)[axis] - plane, ds = cs - s, dy = cy - y;
                float dd = da * da + ds * ds + dy * dy;
                if (dd < best_d)
                    best_d = dd, best = t;
            }
        }
    }
    return best;
}

/* ---- output ---- */

static int grow(ctx *c, int more)
{
    if (c->on + more <= c->ocap)
        return 1;
    int cap = c->ocap ? c->ocap * 2 : 3072;
    while (cap < c->on + more)
        cap *= 2;
    hs_vertex *v = realloc(c->ov, sizeof *v * (size_t)cap);
    if (v)
        c->ov = v;
    hs_colour_src *cs = realloc(c->ocs, sizeof *cs * (size_t)cap);
    if (cs)
        c->ocs = cs;
    uint32_t *src = realloc(c->osrc, sizeof *src * (size_t)(cap / 3 + 1));
    if (src)
        c->osrc = src;
    if (!v || !cs || !src) {
        c->oom = 1;
        return 0;
    }
    c->ocap = cap;
    return 1;
}

/* Fills vertex out at (s, y) on the plane, borrowing texture and colour from
 * source triangle t. (ts, ty) is where on t the point maps to. */
static void make_vertex(ctx *c, int axis, float plane, float s, float y, int t, float ts, float ty,
                        hs_vertex *out, hs_colour_src *cs)
{
    int sa = axis == 0 ? 2 : 0;
    float a[2] = {P(c, t, 0)[sa], P(c, t, 0)[1]}, b[2] = {P(c, t, 1)[sa], P(c, t, 1)[1]},
          d[2] = {P(c, t, 2)[sa], P(c, t, 2)[1]}, q[2] = {ts, ty}, w[3] = {1, 0, 0};
    bary(a, b, d, q, w);
    memset(out, 0, sizeof *out);
    out->pos[axis] = plane;
    out->pos[sa] = s;
    out->pos[1] = y;
    out->nrm[axis] = -1.0f;
    for (int i = 0; i < 3; i++) { /* UVs extrapolate: the map from (s, y) to uv is affine */
        out->uv[0] += w[i] * c->v[3 * t + i].uv[0];
        out->uv[1] += w[i] * c->v[3 * t + i].uv[1];
    }
    float sum = 0;
    for (int i = 0; i < 3; i++) { /* colours don't: clamp to the triangle */
        cs->w[i] = w[i] < 0 ? 0 : w[i];
        sum += cs->w[i];
        cs->src[i] = (uint32_t)(3 * t + i);
    }
    for (int i = 0; i < 3; i++)
        cs->w[i] = sum > 0 ? cs->w[i] / sum : (i == 0);
    out->colour = c->v[3 * t].colour;
}

/* Clips a convex polygon to the side of line a->b where orient * cross >= 0. */
static int clip_line(const float (*in)[2], int n, const float a[2], const float b[2], float orient, float (*out)[2])
{
    int m = 0;
    float ex = b[0] - a[0], ey = b[1] - a[1];
    for (int i = 0; i < n; i++) {
        const float *p = in[i], *q = in[(i + 1) % n];
        float dp = orient * (ex * (p[1] - a[1]) - ey * (p[0] - a[0]));
        float dq = orient * (ex * (q[1] - a[1]) - ey * (q[0] - a[0]));
        if (dp >= 0)
            out[m][0] = p[0], out[m][1] = p[1], m++;
        if ((dp >= 0) != (dq >= 0)) {
            float t = dp / (dp - dq);
            out[m][0] = p[0] + t * (q[0] - p[0]), out[m][1] = p[1] + t * (q[1] - p[1]), m++;
        }
    }
    return m;
}

static float poly_area(const float (*poly)[2], int n)
{
    float area = 0;
    for (int i = 0; i < n; i++)
        area += poly[i][0] * poly[(i + 1) % n][1] - poly[(i + 1) % n][0] * poly[i][1];
    return area / 2;
}

/* Emits poly (on the new face, in (s, y)) as a fan textured by source triangle t,
 * where poly shifted by (off_s, off_y) lies on t. */
static void emit_fan(ctx *c, int axis, float plane, const float (*poly)[2], int n, int t, float off_s, float off_y)
{
    float pts[16][2];
    int m = 0;
    for (int i = 0; i < n && n <= 16; i++) { /* drop repeated points the clipping leaves */
        const float *p = poly[i], *q = m ? pts[m - 1] : poly[n - 1];
        if (fabsf(p[0] - q[0]) > 1e-5f || fabsf(p[1] - q[1]) > 1e-5f)
            pts[m][0] = p[0], pts[m][1] = p[1], m++;
    }
    poly = (const float (*)[2])pts, n = m;
    if (n < 3 || !grow(c, 3 * (n - 2)))
        return;
    hs_vertex fan[16];
    hs_colour_src fcs[16];
    for (int i = 0; i < n; i++)
        make_vertex(c, axis, plane, poly[i][0], poly[i][1], t, poly[i][0] + off_s, poly[i][1] + off_y, &fan[i],
                    &fcs[i]);
    float nrm[3] = {0, 0, 0};
    nrm[axis] = -1;
    for (int i = 1; i + 1 < n; i++) {
        int ids[3] = {0, i, i + 1};
        float tri[3][2] = {{poly[0][0], poly[0][1]}, {poly[i][0], poly[i][1]}, {poly[i + 1][0], poly[i + 1][1]}};
        if (fabsf(poly_area((const float (*)[2])tri, 3)) < 1e-5f) /* a sliver along an edge */
            continue;
        const float *A = fan[0].pos, *B = fan[i].pos, *C = fan[i + 1].pos;
        float u[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]}, v[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]};
        float g[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        float dot = g[0] * nrm[0] + g[1] * nrm[1] + g[2] * nrm[2];
        if (dot * (float)c->winding < 0)
            ids[1] = i + 1, ids[2] = i;
        c->osrc[c->on / 3] = (uint32_t)(3 * t);
        for (int j = 0; j < 3; j++) {
            c->ov[c->on] = fan[ids[j]];
            c->ocs[c->on] = fcs[ids[j]];
            c->on++;
        }
    }
}

/* One convex piece of new face. poly holds (s, y) pairs. Returns 1 if the piece
 * found its own source face. A piece without one is built only if may_borrow (a
 * piece below it in the same stretch had a source, so the solid is there), with
 * the nearest riser's texture; otherwise it is dropped.
 *
 * The atlas paints every triangle on its own: the two triangles of one riser
 * quad sit in unrelated places, and a quad has no single UV mapping. So the
 * piece is cut along the source face's own triangles, and each part is mapped
 * through the triangle it lies on. */
static int emit_piece(ctx *c, int axis, float plane, const float (*poly)[2], int n, int may_borrow)
{
    float area = 0, cs = 0, cy = 0;
    for (int i = 0; i < n; i++) {
        const float *p = poly[i], *q = poly[(i + 1) % n];
        float cr = p[0] * q[1] - q[0] * p[1];
        area += cr;
        cs += (p[0] + q[0]) * cr;
        cy += (p[1] + q[1]) * cr;
    }
    if (fabsf(area) < 1e-6f)
        return 0;
    cs /= 3 * area, cy /= 3 * area;

    float w[3];
    if (side_at(c, axis, -1, cs, cy, 0, plane, w) >= 0) {
        c->st.covered++;
        return 0;
    }
    int src = side_at(c, axis, +1, cs, cy, plane, NAN, w), own = src >= 0;
    float off_s = 0, off_y = 0; /* where the piece sits on its source, relative to itself */
    int sa = axis == 0 ? 2 : 0;
    if (src < 0) {
#ifdef HS_DEBUG
        fprintf(stderr, "no source: axis %c plane %.3f s %.3f y %.2f steps\n", axis ? 'z' : 'x', plane, cs, cy / STEP);
#endif
        c->st.no_source++;
        if (!may_borrow || (src = nearest_side(c, axis, plane, cs, cy)) < 0)
            return 0;
        c->st.fallback++;
        /* Lay the piece over the source's own cell and step. */
        float ss = 0, sy = 1e30f;
        for (int j = 0; j < 3; j++)
            ss += P(c, src, j)[sa] / 3, sy = fminf(sy, P(c, src, j)[1]);
        off_s = floorf(ss) - floorf(cs);
        off_y = floorf(sy / STEP + 0.5f) * STEP - floorf(cy / STEP) * STEP;
    }
    c->st.pieces++;

    /* Every source triangle on the source's plane that the (shifted) piece
     * overlaps. The piece lies within one whole s, so one bucket holds them. */
    float src_plane = P(c, src, 0)[axis];
    float shifted[16][2];
    for (int i = 0; i < n; i++)
        shifted[i][0] = poly[i][0] + off_s, shifted[i][1] = poly[i][1] + off_y;
    const strip *st = &c->side[axis ? 1 : 0][0];
    int k = (int)floorf(cs + off_s - st->s0);
    if (k < 0 || k >= st->n)
        return own;
    for (int i = st->start[k]; i < st->start[k + 1]; i++) {
        int t = st->idx[i];
        if (fabsf(P(c, t, 0)[axis] - src_plane) > EPS_PLANE)
            continue;
        float tri[3][2];
        for (int j = 0; j < 3; j++)
            tri[j][0] = P(c, t, j)[sa], tri[j][1] = P(c, t, j)[1];
        float orient = poly_area((const float (*)[2])tri, 3) > 0 ? 1.0f : -1.0f;
        float a[16][2], b[16][2];
        int m = n;
        memcpy(a, shifted, sizeof(float[2]) * (size_t)n);
        for (int e = 0; e < 3 && m >= 3; e++) {
            m = clip_line((const float (*)[2])a, m, tri[e], tri[(e + 1) % 3], orient, b);
            if (m > 13)
                m = 0;
            memcpy(a, b, sizeof(float[2]) * (size_t)m);
        }
        if (m < 3 || fabsf(poly_area((const float (*)[2])a, m)) < 1e-6f)
            continue;
        for (int j = 0; j < m; j++) /* back onto the new face */
            a[j][0] -= off_s, a[j][1] -= off_y;
        emit_fan(c, axis, plane, (const float (*)[2])a, m, t, off_s, off_y);
    }
    return own;
}

/* Clips a convex polygon to y >= lo (keep_above) or y <= hi. */
static int clip_y(const float (*in)[2], int n, float lim, int keep_above, float (*out)[2])
{
    int m = 0;
    for (int i = 0; i < n; i++) {
        const float *p = in[i], *q = in[(i + 1) % n];
        int pin = keep_above ? p[1] >= lim : p[1] <= lim;
        int qin = keep_above ? q[1] >= lim : q[1] <= lim;
        if (pin)
            out[m][0] = p[0], out[m][1] = p[1], m++;
        if (pin != qin) {
            float t = (lim - p[1]) / (q[1] - p[1]);
            out[m][0] = p[0] + t * (q[0] - p[0]), out[m][1] = lim, m++;
        }
    }
    return m;
}

/* The face between L (below) and U (above) over [s0, s1], where U >= L. */
static void emit_span(ctx *c, int axis, float plane, float s0, float s1, float L0, float L1, float U0, float U1)
{
    float quad[4][2] = {{s0, L0}, {s1, L1}, {s1, U1}, {s0, U0}};
    int sourced = 0; /* bottom-up: has a piece below found a source? */
    int k0 = (int)floorf(fminf(L0, L1) / STEP + 1e-3f), k1 = (int)ceilf(fmaxf(U0, U1) / STEP - 1e-3f);
    for (int k = k0; k < k1; k++) {
        float a[8][2], b[8][2];
        int n = clip_y((const float (*)[2])quad, 4, (float)k * STEP, 1, a);
        n = clip_y((const float (*)[2])a, n, (float)(k + 1) * STEP, 0, b);
        if (n >= 3)
            sourced |= emit_piece(c, axis, plane, (const float (*)[2])b, n, sourced);
    }
}

static int cmp_float(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

static void do_plane(ctx *c, int axis, float plane, const int *ups, int nups, float *cuts, float smin, float smax)
{
    int sa = axis == 0 ? 2 : 0;
    int n = 0;
    for (float s = ceilf(smin); s <= smax; s += 1.0f)
        cuts[n++] = s;
    for (int k = 0; k < nups; k++) {
        int t = ups[k];
        for (int i = 0; i < 3; i++) {
            const float *p = P(c, t, i), *q = P(c, t, (i + 1) % 3);
            float dp = p[axis] - plane, dq = q[axis] - plane;
            if (fabsf(dp) <= EPS_PLANE)
                cuts[n++] = p[sa];
            else if (dp * dq < 0)
                cuts[n++] = p[sa] + (q[sa] - p[sa]) * dp / (dp - dq);
        }
    }
    qsort(cuts, (size_t)n, sizeof *cuts, cmp_float);
    for (int i = 0; i + 1 < n; i++) {
        float s0 = cuts[i], s1 = cuts[i + 1];
        if (s1 - s0 < 1e-3f || s1 < smin || s0 > smax)
            continue;
        float d = fminf(1e-3f, (s1 - s0) * 0.25f);
        float in[2], out[2];
        for (int j = 0; j < 2; j++) {
            float s = j ? s1 - d : s0 + d;
            float x = axis == 0 ? plane + EPS_PLANE : s, z = axis == 0 ? s : plane + EPS_PLANE;
            if (!top_at(c, x, z, &in[j]))
                goto next;
            x = axis == 0 ? plane - EPS_PLANE : s, z = axis == 0 ? s : plane - EPS_PLANE;
            if (!top_at(c, x, z, &out[j]) || out[j] < c->ground)
                out[j] = c->ground;
        }
        /* Stretch the samples, taken just inside the stretch, to its ends. */
        float span = (s1 - d) - (s0 + d), su = (in[1] - in[0]) / span, sl = (out[1] - out[0]) / span;
        float U0 = in[0] - su * d, U1 = in[1] + su * d, L0 = out[0] - sl * d, L1 = out[1] + sl * d;
        float h0 = U0 - L0, h1 = U1 - L1;
        if (h0 < MIN_DROP && h1 < MIN_DROP)
            continue;
        if (h0 >= 0 && h1 >= 0) {
            emit_span(c, axis, plane, s0, s1, L0, L1, U0, U1);
        } else { /* U and L cross: keep the part where U is above */
            float t = h0 / (h0 - h1), sm = s0 + t * (s1 - s0), ym = L0 + t * (L1 - L0);
            if (h0 > 0)
                emit_span(c, axis, plane, s0, sm, L0, ym, U0, ym);
            else
                emit_span(c, axis, plane, sm, s1, ym, L1, ym, U1);
        }
    next:;
    }
}

static int build_axis(ctx *c, int axis, const int *ups, int nups)
{
    int sa = axis == 0 ? 2 : 0;
    /* Candidate planes: edges of top triangles that run along s. */
    float *planes = malloc(sizeof(float) * (size_t)(3 * nups + 1));
    int *near = malloc(sizeof(int) * (size_t)(nups + 1));
    float smin = 1e30f, smax = -1e30f;
    for (int i = 0; i < 3 * c->tris; i++)
        smin = fminf(smin, c->v[i].pos[sa]), smax = fmaxf(smax, c->v[i].pos[sa]);
    float *cuts = malloc(sizeof(float) * (size_t)(3 * nups + (int)(smax - smin) + 8));
    if (!planes || !near || !cuts) {
        free(planes), free(near), free(cuts);
        return -1;
    }
    int np = 0;
    for (int k = 0; k < nups; k++)
        for (int i = 0; i < 3; i++) {
            const float *p = P(c, ups[k], i), *q = P(c, ups[k], (i + 1) % 3);
            if (fabsf(p[axis] - q[axis]) < 1e-4f && fabsf(p[sa] - q[sa]) > 1e-3f)
                planes[np++] = roundf(p[axis] * 1024.0f) / 1024.0f;
        }
    qsort(planes, (size_t)np, sizeof *planes, cmp_float);
    for (int i = 0; i < np; i++) {
        if (i > 0 && planes[i] - planes[i - 1] < EPS_PLANE)
            continue;
        c->st.planes++;
        int nn = 0;
        for (int k = 0; k < nups; k++) {
            float lo = 1e30f, hi = -1e30f;
            for (int j = 0; j < 3; j++)
                lo = fminf(lo, P(c, ups[k], j)[axis]), hi = fmaxf(hi, P(c, ups[k], j)[axis]);
            if (lo <= planes[i] + EPS_PLANE && hi >= planes[i] - EPS_PLANE)
                near[nn++] = ups[k];
        }
        do_plane(c, axis, planes[i], near, nn, cuts, smin, smax);
        if (c->oom)
            break;
    }
    free(planes), free(near), free(cuts);
    return c->oom ? -1 : 0;
}

/* ---- sorting the output by source, so each group draws a contiguous run ---- */

static const uint32_t *sort_keys;
static int cmp_tri(const void *a, const void *b)
{
    uint32_t x = sort_keys[*(const int *)a], y = sort_keys[*(const int *)b];
    if (x != y)
        return x < y ? -1 : 1;
    return *(const int *)a - *(const int *)b;
}

static int sort_output(ctx *c)
{
    int nt = c->on / 3;
    int *ord = malloc(sizeof(int) * (size_t)(nt + 1));
    hs_vertex *v = malloc(sizeof *v * (size_t)(c->on + 1));
    hs_colour_src *cs = malloc(sizeof *cs * (size_t)(c->on + 1));
    uint32_t *src = malloc(sizeof *src * (size_t)(nt + 1));
    if (!ord || !v || !cs || !src) {
        free(ord), free(v), free(cs), free(src);
        return -1;
    }
    for (int i = 0; i < nt; i++)
        ord[i] = i;
    sort_keys = c->osrc;
    qsort(ord, (size_t)nt, sizeof *ord, cmp_tri);
    for (int i = 0; i < nt; i++) {
        memcpy(&v[3 * i], &c->ov[3 * ord[i]], 3 * sizeof *v);
        memcpy(&cs[3 * i], &c->ocs[3 * ord[i]], 3 * sizeof *cs);
        src[i] = c->osrc[ord[i]];
    }
    free(ord), free(c->ov), free(c->ocs), free(c->osrc);
    c->ov = v, c->ocs = cs, c->osrc = src;
    return 0;
}

/* ---- public ---- */

int hs_build(const hs_vertex *mesh, int count, hs_faces *out)
{
    memset(out, 0, sizeof *out);
    ctx c;
    memset(&c, 0, sizeof c);
    c.v = mesh;
    c.tris = count / 3;
    if (c.tris < 1)
        return 0;
    int *ups = malloc(sizeof(int) * (size_t)c.tris);
    if (!ups)
        return -1;
    int nups = 0, wind = 0;
    c.ground = 1e30f;
    for (int t = 0; t < c.tris; t++) {
        for (int i = 0; i < 3; i++)
            c.ground = fminf(c.ground, P(&c, t, i)[1]);
        const float *n = N(&c, t);
        if (n[1] > UP_MIN)
            ups[nups++] = t;
        if (fabsf(n[0]) > SIDE_MIN || fabsf(n[2]) > SIDE_MIN) {
            const float *A = P(&c, t, 0), *B = P(&c, t, 1), *C = P(&c, t, 2);
            float u[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]}, v[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]};
            float g[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
            wind += g[0] * n[0] + g[1] * n[1] + g[2] * n[2] > 0 ? 1 : -1;
        }
    }
    c.winding = wind >= 0 ? 1 : -1;

    int rc = -1;
    if (build_grid(&c, ups, nups) < 0)
        goto done;
    for (int a = 0; a < 2; a++)
        for (int s = 0; s < 2; s++)
            if (build_strip(&c, &c.side[a][s], a == 0 ? 0 : 2, s == 0 ? 1 : -1) < 0)
                goto done;
    if (build_axis(&c, 0, ups, nups) < 0 || build_axis(&c, 2, ups, nups) < 0)
        goto done;
    if (sort_output(&c) < 0)
        goto done;
    out->v = c.ov, out->cs = c.ocs, out->src_first = c.osrc, out->count = c.on;
    c.ov = NULL, c.ocs = NULL, c.osrc = NULL;
    rc = 0;
done:
    out->stats = c.st;
    free(ups);
    free(c.tops.start), free(c.tops.idx);
    for (int a = 0; a < 2; a++)
        for (int s = 0; s < 2; s++)
            free(c.side[a][s].start), free(c.side[a][s].idx);
    free(c.ov), free(c.ocs), free(c.osrc);
    return rc;
}

static uint32_t blend(const hs_vertex *mesh, const hs_colour_src *cs)
{
    float ch[4] = {0, 0, 0, 0};
    for (int i = 0; i < 3; i++) {
        uint32_t col = mesh[cs->src[i]].colour;
        for (int k = 0; k < 4; k++)
            ch[k] += cs->w[i] * (float)((col >> (8 * k)) & 0xff);
    }
    uint32_t out = 0;
    for (int k = 0; k < 4; k++) {
        int b = (int)(ch[k] + 0.5f);
        out |= (uint32_t)(b < 0 ? 0 : b > 255 ? 255 : b) << (8 * k);
    }
    return out;
}

void hs_update_colours(const hs_vertex *mesh, hs_faces *f)
{
    for (int i = 0; i < f->count; i++)
        f->v[i].colour = blend(mesh, &f->cs[i]);
}

void hs_group_range(const hs_faces *f, int first, int count, int *start, int *n)
{
    int nt = f->count / 3, lo = 0, hi = nt;
    while (lo < hi) { /* first triangle with src_first >= first */
        int mid = (lo + hi) / 2;
        if (f->src_first[mid] < (uint32_t)first)
            lo = mid + 1;
        else
            hi = mid;
    }
    int a = lo;
    hi = nt;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (f->src_first[mid] < (uint32_t)(first + count))
            lo = mid + 1;
        else
            hi = mid;
    }
    *start = 3 * a;
    *n = 3 * (lo - a);
}

void hs_free(hs_faces *f)
{
    free(f->v), free(f->cs), free(f->src_first);
    memset(f, 0, sizeof *f);
}
