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
 *     mirrored, as the far side of the same solid).
 *  5. Riser tiles are painted for where they sit: a top tile shows the edge of
 *     the top above it (grass, the side of a pool), a bottom tile what it stands
 *     on (a water line). A piece whose far-side tile carries edges it doesn't
 *     have takes the nearest tile painted for its own instead (ticket 16).
 *     Below the solid's own wall (found by walking its far side down from the
 *     top) a piece is earth: plain tiles of the map's outer edge. A house's
 *     face is used only for a house's own back (solid_floor, roof_at). A
 *     castle back takes only its front's plain masonry, the texture patches
 *     the atlas reuses, never the gate or banner painted once (ticket 14).
 *  6. Its colours blend the tops above and in front of it, where it stands,
 *     darkened as the map's sides are; refreshed every frame (ticket 16).
 *  7. The new faces point -a. Back-face culling hides them from the stock
 *     camera, so the Default View is unchanged.
 *  8. Where a roof ends in a diagonal outline less than a cell past a cell
 *     line (a sawtooth of gables, a hip's end), the wall stands flush on that
 *     line and the roof overhangs it as eaves (ticket 27, eave_foot).
 */

#include <math.h>
#include <stdio.h>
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
    unsigned char *part; /* per cell: tops don't cover all of it (a roof's overhang or a chimney past the edge, or no top) */
    unsigned char *outx, *outz; /* per column (w) and row (d): past the map's edge (ticket 31) */
} grid;

/* Side faces bucketed by whole s, for one direction. */
typedef struct {
    float s0;
    int n;
    int *start;
    int *idx;
} strip;

/* What a riser tile (one cell by one step) is painted for. The artists paint a
 * riser's top tile with the edge of the top above it (a grass overhang, the side
 * of a pool of water) and its bottom tile with what it stands on (a water line,
 * a grass fringe). Each is the material of that top, or NO_EDGE for a tile in
 * between (or a foot on nothing: off the map, or a hole). */
#define NO_EDGE (-1)
typedef struct {
    short head, foot;
    unsigned char full;    /* the tile is a whole cell by one step, both triangles there: it can stand in for another */
    unsigned char roof;    /* its face stands under a structure's top (see roof_at): a house or castle front */
    unsigned char house;   /* ... under a house's roof (see house_at), not a castle's flat stone top */
    unsigned char generic; /* both its triangles' texture patches are painted for other tiles too (ticket 14) */
    unsigned char reuse;   /* how many triangles share the rarer of its two patches (up to 255) */
} edges;

typedef struct {
    const hs_vertex *v;
    int tris;
    float ground;
    grid tops;
    strip side[2][2]; /* [axis 0=x 1=z][0 = +a, 1 = -a] */
    int winding;      /* +1 if the game's front faces wind counter-clockwise about their normal */
    edges *tile;      /* per triangle, for the +x/+z side faces: the paint its tile carries */
    unsigned terrain; /* bit per atlas column: top materials of the ground (see build_tiles) */
    unsigned roofing; /* bit per atlas column: materials of sloped tops that aren't ground: house roofs */
    float light[3];   /* per axis (0 = x, 2 = z): how much darker the map's +a sides are than its tops */
    int flags;        /* HS_* */
    /* output under construction */
    hs_vertex *ov;
    hs_colour_src *ocs;
    uint32_t *osrc;
    hs_edit *oshow;   /* per new triangle, with HS_RECORD_TILES: what it shows (ticket 19) */
    hs_edit cur_show; /* ... for the piece being emitted */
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

/* The top surface at (x, z): the highest top triangle over it, or -1; *y gets
 * its height there. */
static int top_tri(const ctx *c, float x, float z, float *y)
{
    const grid *g = &c->tops;
    int cx = (int)floorf(x - g->x0), cz = (int)floorf(z - g->z0);
    if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->d)
        return -1;
    int cell = cz * g->w + cx, found = -1;
    float q[2] = {x, z}, best = -1e30f;
    for (int k = g->start[cell]; k < g->start[cell + 1]; k++) {
        int t = g->idx[k];
        float a[2] = {P(c, t, 0)[0], P(c, t, 0)[2]}, b[2] = {P(c, t, 1)[0], P(c, t, 1)[2]},
              d[2] = {P(c, t, 2)[0], P(c, t, 2)[2]}, w[3];
        if (!bary(a, b, d, q, w) || !inside(w))
            continue;
        float h = w[0] * P(c, t, 0)[1] + w[1] * P(c, t, 1)[1] + w[2] * P(c, t, 2)[1];
        if (h > best)
            best = h, found = t;
    }
    *y = best;
    return found;
}

static int top_at(const ctx *c, float x, float z, float *y) { return top_tri(c, x, z, y) >= 0; }

/* Marks the cells that tops cover only in part (ticket 25). On the town maps a
 * roof's overhang or a chimney reaches up to a cell past the map's -x or -z
 * edge, over nothing. */
static int find_partial_cells(ctx *c)
{
    grid *g = &c->tops;
    g->part = calloc((size_t)g->w * (size_t)g->d, 1);
    if (!g->part)
        return -1;
    for (int cz = 0; cz < g->d; cz++)
        for (int cx = 0; cx < g->w; cx++) {
            int hit = 0;
            float y;
            for (int i = 0; i < 9; i++)
                hit += top_at(c, g->x0 + (float)cx + (float)(1 + 2 * (i % 3)) / 6.0f,
                              g->z0 + (float)cz + (float)(1 + 2 * (i / 3)) / 6.0f, &y);
            g->part[cz * g->w + cx] = hit < 9; /* a sliver can miss every sample: a chimney 0.12 past the edge */
        }
    /* Past the map's edge (ticket 31): the columns and rows from the grid's
     * border in where no cell is covered whole. There only an overhang reaches. */
    g->outx = calloc((size_t)g->w, 1), g->outz = calloc((size_t)g->d, 1);
    if (!g->outx || !g->outz)
        return -1;
    for (int cx = 0; cx < g->w; cx++)
        for (int cz = 0; cz < g->d; cz++)
            if (!g->part[cz * g->w + cx])
                g->outx[cx] = 2; /* 2: has a whole cell */
    for (int cz = 0; cz < g->d; cz++)
        for (int cx = 0; cx < g->w; cx++)
            if (!g->part[cz * g->w + cx])
                g->outz[cz] = 2;
    for (int dir = 0; dir < 2; dir++) {
        for (int i = 0; i < g->w && g->outx[dir ? g->w - 1 - i : i] != 2; i++)
            g->outx[dir ? g->w - 1 - i : i] = 1;
        for (int i = 0; i < g->d && g->outz[dir ? g->d - 1 - i : i] != 2; i++)
            g->outz[dir ? g->d - 1 - i : i] = 1;
    }
    return 0;
}

/* Is the solid side of a whole cell line, at s along it, past the map's edge?
 * On the town maps a hip roof's end reaches a cell past the -x edge, with
 * nothing under it: across its end the top drops to nothing, and a wall went
 * down to the ground there, standing out of the map (bg000_0C_c2_t00, ticket 31).
 * Off-grid lines (a chimney's sides past the edge) are kept. */
static int past_edge(const ctx *c, int axis, float plane, float s)
{
    const grid *g = &c->tops;
    if (fabsf(plane - roundf(plane)) >= EPS_PLANE)
        return 0;
    int ca = (int)roundf(plane - (axis == 0 ? g->x0 : g->z0)), cs = (int)floorf(s - (axis == 0 ? g->z0 : g->x0));
    int cx = axis == 0 ? ca : cs, cz = axis == 0 ? cs : ca;
    return (cx >= 0 && cx < g->w && g->outx[cx] == 1) || (cz >= 0 && cz < g->d && g->outz[cz] == 1);
}

/* The top on the low side of a plane, which the new face rises from. Across a
 * whole cell line, a cell that tops cover only in part (an overhang) is not
 * ground: the wall under it goes down to the ground (ticket 25). Otherwise the
 * overhang counted as the solid running on past the line, and the map's edge
 * under a house was left open from top to bottom (bg000_02_c2_t00). */
static int ground_beyond(const ctx *c, float plane, float x, float z, float *y)
{
    const grid *g = &c->tops;
    if (fabsf(plane - roundf(plane)) < EPS_PLANE) {
        int cx = (int)floorf(x - g->x0), cz = (int)floorf(z - g->z0);
        if (cx >= 0 && cz >= 0 && cx < g->w && cz < g->d && g->part[cz * g->w + cx]) {
            *y = c->ground;
            return 0;
        }
    }
    return top_at(c, x, z, y);
}

/* Where, going back from a whole cell line at s, the top first falls by more
 * than a roof's slope: in sixteenths of a cell (1..16), or 0 if it doesn't
 * within the cell. *after gets the top there (the ground if none). */
static int eave_end(const ctx *c, int axis, float plane, float s, float *after)
{
    float prev, h;
    if (!top_at(c, axis == 0 ? plane - EPS_PLANE : s, axis == 0 ? s : plane - EPS_PLANE, &prev))
        return 0;
    for (int i = 1; i <= 16; i++) {
        float a = plane - (float)i / 16.0f + (i == 16 ? EPS_PLANE : 0);
        if (!top_at(c, axis == 0 ? a : s, axis == 0 ? s : a, &h))
            h = c->ground;
        if (h < prev - 0.25f) {
            *after = h;
            return i;
        }
        prev = h;
    }
    return 0;
}

/* Eaves (ticket 27). Across a whole cell line the top can run on level, yet end
 * less than a cell further along a diagonal outline: the sawtooth of gables at
 * the end of a row of houses (bg000_0B), a hip's end. Planes run along x or z,
 * so nothing closed the house there and its back stood open. The roof past the
 * line is then eaves: the wall stands flush on the line, down to the top below
 * the eaves. An outline running along the line is not eaves: it has its own
 * plane. Returns 1 and the foot's height if the top at (plane, s), of height
 * U, runs on into eaves. */
static int eave_foot(const ctx *c, int axis, float plane, float s, float *L)
{
    if (fabsf(plane - roundf(plane)) >= EPS_PLANE)
        return 0;
    float after, a1, a2, far;
    int k = eave_end(c, axis, plane, s, &after);
    if (!k)
        return 0;
    if (eave_end(c, axis, plane, s + 0.2f, &a1) == k && eave_end(c, axis, plane, s - 0.2f, &a2) == k)
        return 0;
    float a = plane - 1.0f + EPS_PLANE;
    if (!top_at(c, axis == 0 ? a : s, axis == 0 ? s : a, &far))
        far = c->ground;
    *L = fmaxf(fminf(after, far), c->ground);
    return 1;
}

/* The material of the top at (x, z), as the atlas column (1/16 of its width)
 * of the top triangle there: each map's atlas keeps one material per column
 * (water in one, grass in another; which column varies by map). NO_EDGE when
 * there is no top (off the map, or a hole) or it is the mesh's lowest point. *y
 * gets its height, or the ground. */
static int material_at(const ctx *c, float x, float z, float *y)
{
    int t = top_tri(c, x, z, y);
    if (t < 0 || *y < c->ground + MIN_DROP) {
        *y = c->ground;
        return NO_EDGE;
    }
    float u = (c->v[3 * t].uv[0] + c->v[3 * t + 1].uv[0] + c->v[3 * t + 2].uv[0]) / 3;
    return (int)floorf(u * 16.0f);
}

/* The paint a tile at height band k should carry, on a face at plane (axis,
 * a-value) that rises from the top on its `low` side (-1 or +1) to the top on
 * the other side. */
static edges edges_at(const ctx *c, int axis, float plane, float s, int k, int low)
{
    float lx = axis == 0 ? plane + (float)low * EPS_PLANE : s, lz = axis == 0 ? s : plane + (float)low * EPS_PLANE;
    float hx = axis == 0 ? plane - (float)low * EPS_PLANE : s, hz = axis == 0 ? s : plane - (float)low * EPS_PLANE;
    float foot, top;
    int fm = NO_EDGE, tm = material_at(c, hx, hz, &top);
    if (ground_beyond(c, plane, lx, lz, &foot))
        fm = material_at(c, lx, lz, &foot);
    else
        foot = c->ground;
    if (low < 0 && foot >= top - MIN_DROP && eave_foot(c, axis, plane, s, &foot))
        fm = NO_EDGE; /* under eaves */
    edges e = {NO_EDGE, NO_EDGE, 0, 0, 0, 0, 0};
    if (k >= (int)floorf(top / STEP + 0.5f) - 1)
        e.head = (short)tm;
    if (k <= (int)floorf(foot / STEP + 0.5f))
        e.foot = (short)fm;
    return e;
}

/* How badly a tile painted for `have` suits a place that wants `want`: 0 if
 * it fits, 1 if an edge is merely missing, 4 for edge paint where there is no
 * such edge, or of another material. */
static int edge_cost(int want, int have)
{
    if (want == have)
        return 0;
    return have == NO_EDGE ? 1 : 4;
}
static int mismatch(edges want, edges have) { return edge_cost(want.head, have.head) + edge_cost(want.foot, have.foot); }
#define BAD 4

/* A tile is generic if each of its triangles' texture patches is used at least
 * this often (ticket 14). Not 2: some carvings are painted twice, on two
 * neighbouring tiles of one wall. */
#define GENERIC_MIN 3

/* Which tiles matching_side may pick: ground faces only (0), or also */
#define PICK_STRUCTURE 1 /* structures' faces: a house back mirrors its house */
#define PICK_CASTLE 2    /* only a castle front's own plain masonry: its generic tiles, on its own plane */

/* A castle's face: a structure's, not under a house roof. */
static int castle_tile(const edges *e) { return e->roof && !e->house; }

/* The bounds of triangle t in (s, y); 1 if they are one whole cell by one step. */
static int tile_box(const ctx *c, int axis, int t, float box[4])
{
    int sa = axis == 0 ? 2 : 0;
    box[0] = box[2] = 1e30f, box[1] = box[3] = -1e30f;
    for (int i = 0; i < 3; i++) {
        const float *p = P(c, t, i);
        box[0] = fminf(box[0], p[sa]), box[1] = fmaxf(box[1], p[sa]);
        box[2] = fminf(box[2], p[1]), box[3] = fmaxf(box[3], p[1]);
    }
    float k = floorf(box[2] / STEP + 0.5f);
    return fabsf(box[1] - box[0] - 1) < 1e-3f && fabsf(box[0] - roundf(box[0])) < 1e-3f &&
           fabsf(box[2] - k * STEP) < 1e-3f && fabsf(box[3] - (k + 1) * STEP) < 1e-3f;
}

/* If side triangle t (pointing +a) is half of a whole tile, the other half;
 * else -1. */
static int tile_partner(const ctx *c, int axis, int t)
{
    float box[4], other[4];
    if (!tile_box(c, axis, t, box))
        return -1;
    const strip *st = &c->side[axis ? 1 : 0][0];
    int k = (int)floorf((box[0] + box[1]) / 2 - st->s0);
    if (k < 0 || k >= st->n)
        return -1;
    for (int i = st->start[k]; i < st->start[k + 1]; i++) {
        int u = st->idx[i];
        if (u == t || fabsf(P(c, u, 0)[axis] - P(c, t, 0)[axis]) > EPS_PLANE || !tile_box(c, axis, u, other))
            continue;
        if (fabsf(other[0] - box[0]) < 1e-3f && fabsf(other[2] - box[2]) < 1e-3f)
            return u;
    }
    return -1;
}

/* How many triangles of the mesh are painted with the same texture patch as
 * each one (its three UVs, to a quarter texel): per triangle. The atlas paints a
 * plain stretch of masonry, rock or earth once and reuses it across many tiles;
 * a gate, a torch's glow or a banner is painted once, for its one place. */
static int *patch_counts(const ctx *c)
{
    int slots = 1;
    while (slots < 2 * c->tris + 16)
        slots *= 2;
    uint32_t(*key)[3] = malloc(sizeof *key * (size_t)slots);
    int *num = calloc((size_t)slots, sizeof *num), *at = malloc(sizeof(int) * ((size_t)c->tris + 1));
    if (!key || !num || !at) {
        free(key), free(num), free(at);
        return NULL;
    }
    for (int t = 0; t < c->tris; t++) {
        uint32_t q[3];
        for (int i = 0; i < 3; i++) { /* a quarter texel of the 2048x1024 atlas */
            const float *uv = c->v[3 * t + i].uv;
            q[i] = ((uint32_t)lroundf(uv[0] * 8192.0f) & 0xffff) | ((uint32_t)lroundf(uv[1] * 4096.0f) & 0xffff) << 16;
        }
        for (int i = 0; i < 2; i++) /* the same patch whatever the vertex order */
            for (int j = 0; j + 1 < 3 - i; j++)
                if (q[j] > q[j + 1]) {
                    uint32_t x = q[j];
                    q[j] = q[j + 1], q[j + 1] = x;
                }
        uint64_t hash = ((uint64_t)q[0] * 0x9E3779B97F4A7C15ull) ^ ((uint64_t)q[1] * 0xC2B2AE3D27D4EB4Full) ^
                        ((uint64_t)q[2] * 0x165667B19E3779F9ull);
        int h = (int)((hash >> 23) & (uint64_t)(slots - 1));
        while (num[h] && memcmp(key[h], q, sizeof q))
            h = (h + 1) & (slots - 1);
        memcpy(key[h], q, sizeof q);
        num[h]++;
        at[t] = h;
    }
    for (int t = 0; t < c->tris; t++)
        at[t] = num[at[t]];
    free(key), free(num);
    return at;
}

static float outer_plane(const ctx *c, int axis, float s);

/* The atlas column (1/16 of its width) of top triangle t: its material. */
static int top_column(const ctx *c, int t)
{
    return (int)floorf((c->v[3 * t].uv[0] + c->v[3 * t + 1].uv[0] + c->v[3 * t + 2].uv[0]) / 3 * 16.0f);
}

/* Whether the top just inside a face (axis, a-value, at s; inside is the -a
 * side for side = -1) belongs to a structure rather than the ground: a sloped
 * roof, or a material the map's outer edges never stand under (a house's
 * roof tiles, even where they lie flat; a castle's stone). */
static int roof_at(const ctx *c, int axis, float pa, float s, int side)
{
    float x = axis == 0 ? pa + (float)side * EPS_PLANE : s, z = axis == 0 ? s : pa + (float)side * EPS_PLANE, y;
    int t = top_tri(c, x, z, &y);
    if (t < 0)
        return 0;
    if (N(c, t)[1] < 0.95f)
        return 1;
    int col = top_column(c, t);
    return col >= 0 && col < 32 && !(c->terrain & (1u << col));
}

/* Whether that structure is a house rather than a castle (ticket 14): under a
 * sloped roof, or a material that slopes elsewhere on the map (a roof's tiles
 * where they lie flat). A castle's top is flat stone throughout. A house back
 * mirrors its front, windows and all; a castle back takes only its front's
 * plain masonry, never its gate, banner or torch glow. */
static int house_at(const ctx *c, int axis, float pa, float s, int side)
{
    float x = axis == 0 ? pa + (float)side * EPS_PLANE : s, z = axis == 0 ? s : pa + (float)side * EPS_PLANE, y;
    int t = top_tri(c, x, z, &y);
    if (t < 0 || !roof_at(c, axis, pa, s, side))
        return 0;
    int col = top_column(c, t);
    return N(c, t)[1] < 0.95f || (col >= 0 && col < 32 && (c->roofing & (1u << col)));
}

/* Fills tile for every side face pointing +x or +z. */
static int build_tiles(ctx *c)
{
    c->tile = malloc(sizeof *c->tile * ((size_t)c->tris + 1));
    int *patch = patch_counts(c);
    if (!c->tile || !patch) {
        free(patch);
        return -1;
    }
    /* The ground's materials: the tops the map's outer +x and +z edges stand
     * under. The artists built those edges as the map's earth, and they show
     * in the Default View. */
    c->terrain = 0;
    for (int t = 0; t < c->tris; t++) {
        const float *n = N(c, t);
        int axis = n[0] >= SIDE_MIN ? 0 : n[2] >= SIDE_MIN ? 2 : -1;
        if (axis < 0)
            continue;
        int sa = axis == 0 ? 2 : 0;
        float s = (P(c, t, 0)[sa] + P(c, t, 1)[sa] + P(c, t, 2)[sa]) / 3, pa = P(c, t, 0)[axis];
        if (fabsf(pa - outer_plane(c, axis, s)) > EPS_PLANE)
            continue;
        float x = axis == 0 ? pa - EPS_PLANE : s, z = axis == 0 ? s : pa - EPS_PLANE, y;
        int top = top_tri(c, x, z, &y);
        if (top < 0 || N(c, top)[1] < 0.95f)
            continue;
        int col = top_column(c, top);
        if (col >= 0 && col < 32)
            c->terrain |= 1u << col;
    }
    c->roofing = 0;
    for (int t = 0; t < c->tris; t++) {
        const float *n = N(c, t);
        int col = top_column(c, t);
        if (n[1] > UP_MIN && n[1] < 0.95f && col >= 0 && col < 32 && !(c->terrain & (1u << col)))
            c->roofing |= 1u << col;
    }
    for (int t = 0; t < c->tris; t++) {
        memset(&c->tile[t], 0, sizeof c->tile[t]);
        c->tile[t].head = c->tile[t].foot = NO_EDGE;
        const float *n = N(c, t);
        int axis = n[0] >= SIDE_MIN ? 0 : n[2] >= SIDE_MIN ? 2 : -1;
        if (axis < 0)
            continue;
        int sa = axis == 0 ? 2 : 0;
        float s = 0, y = 0;
        for (int i = 0; i < 3; i++)
            s += P(c, t, i)[sa] / 3, y += P(c, t, i)[1] / 3;
        c->tile[t] = edges_at(c, axis, P(c, t, 0)[axis], s, (int)floorf(y / STEP), +1);
        int other = tile_partner(c, axis, t);
        c->tile[t].full = other >= 0;
        c->tile[t].roof = (unsigned char)roof_at(c, axis, P(c, t, 0)[axis], s, -1);
        c->tile[t].house = (unsigned char)house_at(c, axis, P(c, t, 0)[axis], s, -1);
        c->tile[t].generic = other >= 0 && patch[t] >= GENERIC_MIN && patch[other] >= GENERIC_MIN;
        int r = other >= 0 && patch[other] < patch[t] ? patch[other] : patch[t];
        c->tile[t].reuse = (unsigned char)(r > 255 ? 255 : r);
    }
    free(patch);
    return 0;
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

/* The a-value of the map's outer edge pointing (axis, +1) at s: the furthest
 * such face, the side of the map's earth. NaN if none. */
static float outer_plane(const ctx *c, int axis, float s)
{
    const strip *st = &c->side[axis ? 1 : 0][0];
    int k = (int)floorf(s - st->s0);
    float best = NAN;
    if (k < 0 || k >= st->n)
        return best;
    for (int i = st->start[k]; i < st->start[k + 1]; i++) {
        float a = P(c, st->idx[i], 0)[axis];
        if (!(a <= best))
            best = a;
    }
    return best;
}

/* The existing side face pointing (axis, +1) whose paint best suits a piece
 * that wants `want`, within MATCH_RING cells along s, of the kinds in `pick`
 * (PICK_*); -1 if none. Among equals it prefers tiles of the face at a-value
 * like_plane (NaN: none), then of the map's outer edge (its earth), then any
 * wall; then the nearest. A cliff stays the same cliff, rather than turning
 * into a castle or a house front. With PICK_CASTLE it keeps to like_plane and
 * prefers the most reused tiles. *cost gets its mismatch. */
#define MATCH_RING 6
static int matching_side(const ctx *c, int axis, float plane, float s, float y, edges want, float like_plane,
                         int pick, int *cost)
{
    float edge_plane = outer_plane(c, axis, s);
    const strip *st = &c->side[axis ? 1 : 0][0];
    int sa = axis == 0 ? 2 : 0;
    int best = -1;
    float best_score = 1e30f;
    for (int ring = 0; ring <= MATCH_RING && ring < st->n; ring++) {
        for (int dir = -1; dir <= 1; dir += 2) {
            int k = (int)floorf(s - st->s0) + dir * ring;
            if (k < 0 || k >= st->n || (ring == 0 && dir > 0))
                continue;
            for (int i = st->start[k]; i < st->start[k + 1]; i++) {
                int t = st->idx[i];
                const edges *e = &c->tile[t];
                if (!e->full || (e->roof && !(pick & PICK_STRUCTURE)) ||
                    ((pick & PICK_CASTLE) &&
                     (!castle_tile(e) || !e->generic || fabsf(P(c, t, 0)[axis] - like_plane) > EPS_PLANE)))
                    continue;
                float cs = 0, cy = 0;
                for (int j = 0; j < 3; j++)
                    cs += P(c, t, j)[sa] / 3, cy += P(c, t, j)[1] / 3;
                float da = P(c, t, 0)[axis] - plane, ds = cs - s, dy = cy - y;
                float score = 1e4f * (float)mismatch(want, c->tile[t]) + da * da + ds * ds + dy * dy;
                float pa = P(c, t, 0)[axis];
                if (like_plane == like_plane && fabsf(pa - like_plane) > EPS_PLANE)
                    score += fabsf(pa - edge_plane) <= EPS_PLANE ? 5e2f : 1e3f;
                if (pick & PICK_CASTLE) /* the plainest masonry: the tiles the atlas reuses most */
                    score += 200.0f / (float)e->reuse;
                if (score < best_score)
                    best_score = score, best = t;
            }
        }
    }
    if (best >= 0)
        *cost = mismatch(want, c->tile[best]);
    return best;
}

/* Tile t is a plain one (no edge paint) on some wall. Rather than repeat it
 * down the new face, wrap the wall's whole run of plain tiles at t's s, as a
 * texture repeats: the tile for band k. With generic_only, a castle's, the run
 * skips its one-off tiles, so the gate doesn't come back lower down. Returns t
 * if there is no better one. */
static int wrap_plain(const ctx *c, int axis, int t, int k, int generic_only)
{
    const strip *st = &c->side[axis ? 1 : 0][0];
    float box[4], plane = P(c, t, 0)[axis];
    tile_box(c, axis, t, box);
    int b = (int)floorf((box[0] + box[1]) / 2 - st->s0), lo = 1 << 30, hi = -(1 << 30);
    if (b < 0 || b >= st->n)
        return t;
    for (int pass = 0; pass < 2; pass++) {
        int want = 0;
        if (pass == 1) {
            if (hi < lo)
                return t;
            int n = hi - lo + 1;
            want = lo + (((k - lo) % n) + n) % n;
        }
        for (int i = st->start[b]; i < st->start[b + 1]; i++) {
            int u = st->idx[i];
            if (!c->tile[u].full || c->tile[u].head != NO_EDGE || c->tile[u].foot != NO_EDGE ||
                (generic_only && !c->tile[u].generic) || fabsf(P(c, u, 0)[axis] - plane) > EPS_PLANE)
                continue;
            float ub[4];
            tile_box(c, axis, u, ub);
            if (fabsf(ub[0] - box[0]) > 1e-3f)
                continue;
            int band = (int)floorf(ub[2] / STEP + 0.5f);
            if (pass == 0)
                lo = band < lo ? band : lo, hi = band > hi ? band : hi;
            else if (band == want)
                return u;
        }
    }
    return t;
}

/* Whether the face of side triangle t has a plain tile (no edge paint) at s. */
static int has_plain(const ctx *c, int axis, int t, float s)
{
    const strip *st = &c->side[axis ? 1 : 0][0];
    int b = (int)floorf(s - st->s0);
    if (b < 0 || b >= st->n)
        return 0;
    for (int i = st->start[b]; i < st->start[b + 1]; i++) {
        int u = st->idx[i];
        if (c->tile[u].full && c->tile[u].head == NO_EDGE && c->tile[u].foot == NO_EDGE &&
            fabsf(P(c, u, 0)[axis] - P(c, t, 0)[axis]) <= EPS_PLANE)
            return 1;
    }
    return 0;
}

/* How far down a new face (at plane, s, from top U to foot L) the solid's own
 * walls reach on its far side; below that it is the map's earth. Walking down
 * from the top, the far side is first the solid's own faces: steps that drop
 * straight from one another (the castle's top risers into the castle front).
 * The walk stops at the first such face with plain tiles, a wall of its own
 * (the castle front, a tall riser), which reaches down to its foot. It also
 * stops where the next face rises above the new face's own top: that is
 * something else standing further back, a house behind a cliff, whose windows
 * don't belong in the cliff. (Rising only back up to that top is the solid's
 * own top dipping, as in a tower's crenellated roof.) A face under a sloped
 * top is a house front, and belongs only to a new face that is itself under a
 * roof. With no wall of its own found, only the top step keeps its far side.
 * Returns that floor. */
static float solid_floor(const ctx *c, int axis, float plane, float s, float U, float L)
{
    float y = U - STEP / 2, first_foot = NAN, w[3];
    for (int guard = 0; guard < 128 && y > L; guard++) {
        int t = side_at(c, axis, +1, s, y, plane, NAN, w);
        if (t < 0)
            break;
        float pa = P(c, t, 0)[axis], top, foot;
        float tx = axis == 0 ? pa - EPS_PLANE : s, tz = axis == 0 ? s : pa - EPS_PLANE;
        float fx = axis == 0 ? pa + EPS_PLANE : s, fz = axis == 0 ? s : pa + EPS_PLANE;
        if (!top_at(c, tx, tz, &top))
            top = U;
        if (!top_at(c, fx, fz, &foot) || foot < c->ground)
            foot = c->ground;
        if (top > U + MIN_DROP || (c->tile[t].roof && !roof_at(c, axis, plane, s, +1)))
            break;
        if (has_plain(c, axis, t, s))
            return foot;
        if (first_foot != first_foot)
            first_foot = foot;
        y = foot - STEP / 2;
    }
    /* No wall of its own: a staircase or a step seen from behind. Its top step
     * keeps its far side; below that is earth. If even the first face behind
     * belongs to something taller standing there, it is earth from the top. */
    return first_foot == first_foot ? first_foot : (side_at(c, axis, +1, s, U - STEP / 2, plane, NAN, w) >= 0 ? U : L);
}

/* The top of the wall a new face closes, at s: the highest top just inside
 * the plane at s and one cell either side, so a column one step lower than its
 * neighbours (a tower's notch) counts as the same wall. */
static float wall_top(const ctx *c, int axis, float plane, float s, float U)
{
    for (int d = -1; d <= 1; d += 2) {
        float x = axis == 0 ? plane + EPS_PLANE : s + (float)d, z = axis == 0 ? s + (float)d : plane + EPS_PLANE, y;
        if (top_at(c, x, z, &y) && y > U)
            U = y;
    }
    return U;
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
    hs_edit *show = c->oshow;
    if (c->flags & HS_RECORD_TILES) {
        show = realloc(c->oshow, sizeof *show * (size_t)(cap / 3 + 1));
        if (show)
            c->oshow = show;
    }
    if (!v || !cs || !src || ((c->flags & HS_RECORD_TILES) && !show)) {
        c->oom = 1;
        return 0;
    }
    c->ocap = cap;
    return 1;
}

/* Adds the weights of the top triangle at (x, z) to cs's near-light sources,
 * scaled by k. Returns 0 if there is no top there. */
static int add_top(const ctx *c, float x, float z, float k, hs_colour_src *cs, int slot)
{
    float y;
    int t = top_tri(c, x, z, &y);
    if (t < 0)
        return 0;
    float a[2] = {P(c, t, 0)[0], P(c, t, 0)[2]}, b[2] = {P(c, t, 1)[0], P(c, t, 1)[2]},
          d[2] = {P(c, t, 2)[0], P(c, t, 2)[2]}, q[2] = {x, z}, w[3] = {1, 0, 0};
    bary(a, b, d, q, w);
    float sum = 0;
    for (int i = 0; i < 3; i++)
        w[i] = w[i] < 0 ? 0 : w[i], sum += w[i];
    for (int i = 0; i < 3; i++) {
        cs->lit[slot + i] = (uint32_t)(3 * t + i);
        cs->lw[slot + i] = k * (sum > 0 ? w[i] / sum : (i == 0));
    }
    return 1;
}

/* Lights the new vertex at (s, y) from where it stands, not from its far side,
 * whose shadows are those of another place: the solid's own top at the face's
 * upper edge, blended towards the top in front of its foot by height, as the
 * stock sides are lit. The RGB is then darkened by how much darker the map's
 * sides are than its tops (the baked light comes from one side). */
static void near_light_at(const ctx *c, int axis, float ux, float uz, float lx, float lz, float y, hs_colour_src *cs);
static void near_light(const ctx *c, int axis, float plane, float s, float y, hs_colour_src *cs)
{
    float ux = axis == 0 ? plane + EPS_PLANE : s, uz = axis == 0 ? s : plane + EPS_PLANE;
    float lx = axis == 0 ? plane - EPS_PLANE : s, lz = axis == 0 ? s : plane - EPS_PLANE;
    near_light_at(c, axis, ux, uz, lx, lz, y, cs);
}

/* The same, with the solid's top read at (ux, uz) and the top in front at (lx, lz). */
static void near_light_at(const ctx *c, int axis, float ux, float uz, float lx, float lz, float y, hs_colour_src *cs)
{
    memset(cs->lit, 0, sizeof cs->lit);
    memset(cs->lw, 0, sizeof cs->lw);
    cs->scale = c->light[axis];
    float U, L;
    if (!top_at(c, ux, uz, &U)) {
        cs->scale = 0; /* no top above: keep the far side's light */
        return;
    }
    float f = 1;
    if (top_at(c, lx, lz, &L) && L >= c->ground + MIN_DROP && U - L > MIN_DROP) {
        f = (y - L) / (U - L);
        f = f < 0 ? 0 : f > 1 ? 1 : f;
    }
    add_top(c, ux, uz, f, cs, 0);
    if (f < 1)
        add_top(c, lx, lz, 1 - f, cs, 3);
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
    near_light(c, axis, plane, s, y, cs);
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
/* A piece laid over another tile than the one behind it samples that tile's
 * texture right up to its edge, and the filtering then picks up a sliver of
 * whatever the atlas paints next to it: a light hairline between rows. Its UVs
 * are therefore pulled in towards the tile's centre by about a texel (a tile is
 * some 45 texels across). */
#define INSET 0.95f

static void emit_poly(ctx *c, int axis, const float (*poly)[2], const hs_vertex *fan, const hs_colour_src *fcs, int n,
                      uint32_t src);

static void emit_fan(ctx *c, int axis, float plane, const float (*poly)[2], int n, int t, float off_s, float off_y,
                     const float *centre)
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
    for (int i = 0; i < n; i++) {
        float ts = poly[i][0] + off_s, ty = poly[i][1] + off_y;
        if (centre)
            ts = centre[0] + (ts - centre[0]) * INSET, ty = centre[1] + (ty - centre[1]) * INSET;
        make_vertex(c, axis, plane, poly[i][0], poly[i][1], t, ts, ty, &fan[i], &fcs[i]);
    }
    emit_poly(c, axis, poly, fan, fcs, n, (uint32_t)(3 * t));
}

/* Emits a convex polygon (n vertices, (s, y) in poly, built in fan and fcs) as
 * triangles wound like the map's own side faces, drawn with source vertex src. */
static void emit_poly(ctx *c, int axis, const float (*poly)[2], const hs_vertex *fan, const hs_colour_src *fcs, int n,
                      uint32_t src)
{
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
        c->osrc[c->on / 3] = src;
        if (c->flags & HS_RECORD_TILES)
            c->oshow[c->on / 3] = c->cur_show;
        for (int j = 0; j < 3; j++) {
            c->ov[c->on] = fan[ids[j]];
            c->ocs[c->on] = fcs[ids[j]];
            c->on++;
        }
    }
}

/* One convex piece of new face. poly holds (s, y) pairs. A piece with no source
 * face of its own (nothing on the far side reaches that deep) borrows a tile, as
 * matching_side or the nearest riser gives it. Every piece is built: dropping
 * them left slots down the back of the map, open to the sky, wherever the far
 * side ends higher than the near side (ticket 29; bg014_0B, bg021_04).
 *
 * The atlas paints every triangle on its own: the two triangles of one riser
 * quad sit in unrelated places, and a quad has no single UV mapping. So the
 * piece is cut along the source face's own triangles, and each part is mapped
 * through the triangle it lies on. */
/* Lays a piece at (cs, cy) over source triangle t's own cell and step. */
static void lay_over(const ctx *c, int axis, int t, float cs, float cy, float *off_s, float *off_y)
{
    int sa = axis == 0 ? 2 : 0;
    float ss = 0, sy = 1e30f;
    for (int j = 0; j < 3; j++)
        ss += P(c, t, j)[sa] / 3, sy = fminf(sy, P(c, t, j)[1]);
    *off_s = floorf(ss) - floorf(cs);
    *off_y = floorf(sy / STEP + 0.5f) * STEP - floorf(cy / STEP) * STEP;
}

/* Convex parts of a piece, on the new face. */
#define MAX_PARTS 24
#define MIN_REST 1e-4f /* smaller leftovers of a piece are rounding along an edge */
typedef struct {
    int n, m[MAX_PARTS];
    float p[MAX_PARTS][16][2];
} poly_set;
static void emit_from(ctx *c, int axis, float plane, const float (*poly)[2], int n, float src_plane, float off_s,
                      float off_y, const float *centre, int cat, poly_set *got);
static void fill_rest(ctx *c, int axis, float plane, const float (*poly)[2], int n, float behind, const poly_set *got,
                      edges seek, int pick, int cat, int depth);

/* Is the solid at (plane, s, y) a thin board: a +a face stands within
 * BOARD_DEPTH beyond the plane, and past it the top is below y? Some props are
 * cut-outs modelled on a face or two, their outline traced by the triangles:
 * the gallows on bg214_01's stone block is a board a sixth of a cell thick,
 * capped by a strip of top. Under the cap, pieces outside the board's outline
 * have no face behind them; built with a borrowed tile, they filled the whole
 * rectangle under the cap, a tall slab standing out of the cut-out from behind.
 * Such pieces are dropped; those inside the outline mirror the board. */
#define BOARD_DEPTH 0.3f
static int thin_board(const ctx *c, int axis, float plane, float s, float y)
{
    float x = axis == 0 ? plane + BOARD_DEPTH : s, z = axis == 0 ? s : plane + BOARD_DEPTH, h;
    if (top_at(c, x, z, &h) && h >= y)
        return 0;
    const strip *st = &c->side[axis ? 1 : 0][0];
    int sa = axis == 0 ? 2 : 0, k = (int)floorf(s - st->s0);
    if (k < 0 || k >= st->n)
        return 0;
    for (int i = st->start[k]; i < st->start[k + 1]; i++) {
        int t = st->idx[i];
        float pa = P(c, t, 0)[axis], lo = 1e30f, hi = -1e30f;
        if (pa <= plane + EPS_PLANE || pa > plane + BOARD_DEPTH)
            continue;
        for (int j = 0; j < 3; j++)
            lo = fminf(lo, P(c, t, j)[sa]), hi = fmaxf(hi, P(c, t, j)[sa]);
        if (lo <= s + EPS_PLANE && hi >= s - EPS_PLANE)
            return 1;
    }
    return 0;
}

static void emit_piece(ctx *c, int axis, float plane, const float (*poly)[2], int n, float floor_y)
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
        return;
    cs /= 3 * area, cy /= 3 * area;

    float w[3];
    if (side_at(c, axis, -1, cs, cy, 0, plane, w) >= 0) {
        c->st.covered++;
        return;
    }
    int src = side_at(c, axis, +1, cs, cy, plane, NAN, w);
    float off_s = 0, off_y = 0; /* where the piece sits on its source, relative to itself */

    /* The far side's tile can be painted for other edges than this piece has:
     * the side of a pool of water, a grass overhang or a water line, carried
     * onto a face on dry ground or onto the middle of a wall. Such a piece takes
     * the nearest tile painted for its own edges instead, if one fits better. */
    edges want = edges_at(c, axis, plane, cs, (int)floorf(cy / STEP), -1);
    /* A replacement only needs the right top edge: tiles with the right foot
     * paint are often the ground floor of a house front, and a window in a
     * cliff is worse than a bottom tile without its grass fringe. */
    edges seek = want;
    seek.foot = NO_EDGE;
    int cost = 0, laid = 0;
    /* What this piece's own solid is: ground, a house (its back mirrors its
     * front) or a castle (its back is its front's plain masonry). */
    int pick = 0, castle = 0;
    if (roof_at(c, axis, plane, cs, +1)) {
        pick = PICK_STRUCTURE;
        castle = (c->flags & HS_PLAIN_CASTLE) && !house_at(c, axis, plane, cs, +1);
    }
#ifdef HS_DEBUG
    int cat = src >= 0 ? 1 : 4; /* how the piece got its tile, for tools/hstest/render cat */
#endif
    if (src >= 0 && (c->flags & HS_MATCH_EDGES) && cy < floor_y) {
        /* Below the solid's own walls: plain earth, as the map's outer edge
         * shows it (dirt, plain stone), with this piece's own edge paint. */
        c->st.earth++;
        int alt = matching_side(c, axis, plane, cs, cy, seek, outer_plane(c, axis, cs), 0, &cost);
        if (alt >= 0) {
            if (seek.head == NO_EDGE)
                alt = wrap_plain(c, axis, alt, (int)floorf(cy / STEP), 0);
            src = alt;
            lay_over(c, axis, src, cs, cy, &off_s, &off_y);
            laid = 1;
#ifdef HS_DEBUG
            cat = 3;
#endif
        }
    } else if (src >= 0) {
        int have = mismatch(want, c->tile[src]);
        /* A castle back keeps its front's tile only if that is plain masonry
         * the atlas reuses: the gate, the banner and the torches' glow are
         * painted once, for the front alone (ticket 14). */
        int feature = castle && !c->tile[src].generic;
        if ((have >= BAD || feature) && (c->flags & HS_MATCH_EDGES)) {
            if (feature)
                c->st.feature++;
            else
                c->st.misfit++;
            /* A one-off tile takes the nearest plain masonry of the same front,
             * painted for both its edges (they are its own wall's tiles, so a
             * water line at the foot only where it stands in water). A front
             * with none near (every tile painted once) keeps its mirror, as
             * ticket 16 drew it. */
            float like = P(c, src, 0)[axis];
            int alt = feature ? matching_side(c, axis, plane, cs, cy, want, like, pick | PICK_CASTLE, &cost)
                              : matching_side(c, axis, plane, cs, cy, seek, like, pick, &cost);
            if (alt >= 0 && (feature || mismatch(want, c->tile[alt]) < have)) {
                if (seek.head == NO_EDGE)
                    alt = wrap_plain(c, axis, alt, (int)floorf(cy / STEP), feature);
                src = alt, c->st.resourced++;
                lay_over(c, axis, src, cs, cy, &off_s, &off_y);
                laid = 1;
#ifdef HS_DEBUG
                cat = feature ? 5 : 2;
#endif
            }
#ifdef HS_DEBUG
            else
                fprintf(stderr, "kept: %s axis %c plane %.3f s %.3f y %.2f steps\n", feature ? "feature" : "misfit",
                        axis ? 'z' : 'x', plane, cs, cy / STEP);
#endif
        }
    } else {
#ifdef HS_DEBUG
        fprintf(stderr, "no source: axis %c plane %.3f s %.3f y %.2f steps\n", axis ? 'z' : 'x', plane, cs, cy / STEP);
#endif
        c->st.no_source++;
        if (thin_board(c, axis, plane, cs, cy))
            return;
        src = (c->flags & HS_MATCH_EDGES) ? matching_side(c, axis, plane, cs, cy, seek, NAN, pick, &cost) : -1;
        if (src < 0 && (src = nearest_side(c, axis, plane, cs, cy)) < 0)
            return;
        c->st.fallback++;
        lay_over(c, axis, src, cs, cy, &off_s, &off_y);
        laid = (c->flags & HS_MATCH_EDGES) != 0;
    }
    c->st.pieces++;

    float centre[2] = {floorf(cs + off_s) + 0.5f, (floorf((cy + off_y) / STEP) + 0.5f) * STEP};
    if (c->flags & HS_RECORD_TILES) { /* the tile this piece shows, for the editor's eyedropper */
        hs_edit *e = &c->cur_show;
        memset(e, 0, sizeof *e);
        e->axis = axis, e->plane = plane, e->s = (int)floorf(cs), e->k = (int)floorf(cy / STEP);
        e->kind = HS_SRC_SIDE, e->src_axis = axis, e->src_sign = 1, e->src_plane = P(c, src, 0)[axis];
        e->src_s = (int)floorf(cs + off_s), e->src_k = (int)floorf((cy + off_y) / STEP);
    }

#ifndef HS_DEBUG
    int cat = 0;
#endif
    float src_plane = P(c, src, 0)[axis];
    poly_set got;
    emit_from(c, axis, plane, poly, n, src_plane, off_s, off_y, laid ? centre : NULL, cat, &got);
    if (!laid)
        fill_rest(c, axis, plane, poly, n, src_plane, &got, seek, pick, cat, 0);
}

/* Emits the part of piece poly that the source faces on src_plane cover, the
 * piece shifted by (off_s, off_y) onto them: every source triangle on that
 * plane the shifted piece overlaps, each part mapped through its own triangle.
 * The piece lies within one whole s, so one bucket holds them. The covered
 * parts (on the new face) go into got. */
static void emit_from(ctx *c, int axis, float plane, const float (*poly)[2], int n, float src_plane, float off_s,
                      float off_y, const float *centre, int cat, poly_set *got)
{
    int sa = axis == 0 ? 2 : 0;
    got->n = 0;
    float shifted[16][2], cs = 0;
    for (int i = 0; i < n; i++)
        shifted[i][0] = poly[i][0] + off_s, shifted[i][1] = poly[i][1] + off_y, cs += shifted[i][0] / (float)n;
    const strip *st = &c->side[axis ? 1 : 0][0];
    int k = (int)floorf(cs - st->s0);
    if (k < 0 || k >= st->n)
        return;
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
        if (got->n < MAX_PARTS) {
            memcpy(got->p[got->n], a, sizeof(float[2]) * (size_t)m);
            got->m[got->n++] = m;
        }
        int before = c->on;
        emit_fan(c, axis, plane, (const float (*)[2])a, m, t, off_s, off_y, centre);
#ifdef HS_DEBUG
        for (int j = before; j < c->on; j++)
            c->ov[j].nrm[1] = 0.001f * (float)cat;
#else
        (void)before, (void)cat;
#endif
    }
}

/* Convex poly minus convex cut: the parts of poly outside cut, appended to out. */
static void subtract(const float (*poly)[2], int n, const float (*cut)[2], int m, poly_set *out)
{
    float orient = poly_area(cut, m) > 0 ? 1.0f : -1.0f;
    float in[16][2], o[18][2], rest[18][2];
    int k = n;
    memcpy(in, poly, sizeof(float[2]) * (size_t)n);
    for (int e = 0; e < m && k >= 3; e++) {
        int no = clip_line((const float (*)[2])in, k, cut[e], cut[(e + 1) % m], -orient, o);
        if (no >= 3 && no <= 16 && fabsf(poly_area((const float (*)[2])o, no)) >= MIN_REST && out->n < MAX_PARTS) {
            memcpy(out->p[out->n], o, sizeof(float[2]) * (size_t)no);
            out->m[out->n++] = no;
        }
        k = clip_line((const float (*)[2])in, k, cut[e], cut[(e + 1) % m], orient, rest);
        if (k > 16)
            return;
        memcpy(in, rest, sizeof(float[2]) * (size_t)k);
    }
}

/* The face behind a piece can cover only part of it: a chimney or a dormer
 * standing in front of a house's wall, its outline cutting through the piece.
 * The rest is then textured by the next face further back, or, with none (a
 * gable sloping away), laid over a whole tile as a piece with no source of its
 * own is: the solid is there, since part of the piece found a face behind it
 * (bg000_05: the wall above a chimney was left open). A piece the faces
 * behind cover whole is unchanged. */
static void fill_rest(ctx *c, int axis, float plane, const float (*poly)[2], int n, float behind, const poly_set *got,
                      edges seek, int pick, int cat, int depth)
{
    float covered = 0;
    for (int i = 0; i < got->n; i++)
        covered += fabsf(poly_area((const float (*)[2])got->p[i], got->m[i]));
    if (fabsf(poly_area(poly, n)) - covered < MIN_REST || depth >= 3)
        return;
    poly_set rest, next; /* the piece minus every covered part */
    rest.n = 1, rest.m[0] = n;
    memcpy(rest.p[0], poly, sizeof(float[2]) * (size_t)n);
    for (int i = 0; i < got->n; i++) {
        next.n = 0;
        for (int j = 0; j < rest.n; j++)
            subtract((const float (*)[2])rest.p[j], rest.m[j], (const float (*)[2])got->p[i], got->m[i], &next);
        rest = next;
    }
    for (int j = 0; j < rest.n; j++) {
        const float (*f)[2] = (const float (*)[2])rest.p[j];
        float a = poly_area(f, rest.m[j]), fs = 0, fy = 0, w[3];
        if (fabsf(a) < MIN_REST)
            continue;
        for (int i = 0; i < rest.m[j]; i++) {
            const float *p = f[i], *q = f[(i + 1) % rest.m[j]];
            float cr = p[0] * q[1] - q[0] * p[1];
            fs += (p[0] + q[0]) * cr, fy += (p[1] + q[1]) * cr;
        }
        fs /= 6 * a, fy /= 6 * a;
        int t = side_at(c, axis, +1, fs, fy, behind, NAN, w);
        poly_set more;
        if (t >= 0) {
            emit_from(c, axis, plane, f, rest.m[j], P(c, t, 0)[axis], 0, 0, NULL, cat, &more);
            fill_rest(c, axis, plane, f, rest.m[j], P(c, t, 0)[axis], &more, seek, pick, cat, depth + 1);
            continue;
        }
        int cost = 0;
        t = (c->flags & HS_MATCH_EDGES) ? matching_side(c, axis, plane, fs, fy, seek, NAN, pick, &cost) : -1;
        if (t < 0 && (t = nearest_side(c, axis, plane, fs, fy)) < 0)
            continue;
        float off_s, off_y;
        lay_over(c, axis, t, fs, fy, &off_s, &off_y);
        float centre[2] = {floorf(fs + off_s) + 0.5f, (floorf((fy + off_y) / STEP) + 0.5f) * STEP};
        emit_from(c, axis, plane, f, rest.m[j], P(c, t, 0)[axis], off_s, off_y,
                  (c->flags & HS_MATCH_EDGES) ? centre : NULL, cat, &more);
    }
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

    float floor_y = (c->flags & HS_MATCH_EDGES)
                        ? solid_floor(c, axis, plane, (s0 + s1) / 2, wall_top(c, axis, plane, (s0 + s1) / 2, fmaxf(U0, U1)),
                                      fminf(L0, L1))
                        : -1e30f;
    int k0 = (int)floorf(fminf(L0, L1) / STEP + 1e-3f), k1 = (int)ceilf(fmaxf(U0, U1) / STEP - 1e-3f);
    for (int k = k0; k < k1; k++) {
        float a[8][2], b[8][2];
        int n = clip_y((const float (*)[2])quad, 4, (float)k * STEP, 1, a);
        n = clip_y((const float (*)[2])a, n, (float)(k + 1) * STEP, 0, b);
        if (n >= 3)
            emit_piece(c, axis, plane, (const float (*)[2])b, n, floor_y);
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
        if (s1 - s0 < 1e-3f || s1 < smin || s0 > smax || past_edge(c, axis, plane, (s0 + s1) * 0.5f))
            continue;
        float d = fminf(1e-2f, (s1 - s0) * 0.25f); /* well inside the stretch: a 45-degree edge crossing at its end runs through (plane + EPS_PLANE, s1 - EPS_PLANE) */
        float in[2], out[2];
        for (int j = 0; j < 2; j++) {
            float s = j ? s1 - d : s0 + d;
            float x = axis == 0 ? plane + EPS_PLANE : s, z = axis == 0 ? s : plane + EPS_PLANE;
            if (!top_at(c, x, z, &in[j]))
                goto next;
            x = axis == 0 ? plane - EPS_PLANE : s, z = axis == 0 ? s : plane - EPS_PLANE;
            if (!ground_beyond(c, plane, x, z, &out[j]) || out[j] < c->ground)
                out[j] = c->ground;
            if (out[j] >= in[j] - MIN_DROP)
                eave_foot(c, axis, plane, s, &out[j]);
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

/* ---- ticket 33: boards drawn from both sides ---- */

/* Does the new triangle have no tile the editor can name? Marked by a normal
 * with a trace of the other horizontal axis. Edits and light levelling skip it. */
static int unpaintable(const hs_vertex *v) { return v->nrm[0] != 0 && v->nrm[2] != 0; }

/* Some props are cut-outs: boards modelled on a +x and a +z face, their outline
 * traced by the triangles, with a strip of top as a cap. The gallows on
 * bg214_01's stone block is one, a sixth of a cell thick. Turned, the board
 * facing away was culled and nothing stood for it: only one face of the
 * gallows showed. Every +a triangle of such a board is drawn again facing -a,
 * in place, with its own texture and colours.
 *
 * A board: BOARD_DEPTH behind the face the top is below it, or there is none
 * (no solid behind it). A railing or a fence post is one too. */
static int build_boards(ctx *c)
{
    for (int t = 0; t < c->tris && !c->oom; t++) {
        const float *n = N(c, t);
        int axis = n[0] >= SIDE_MIN ? 0 : n[2] >= SIDE_MIN ? 2 : -1;
        if (axis < 0)
            continue;
        int sa = axis == 0 ? 2 : 0;
        float a = P(c, t, 0)[axis], s = 0, y = 0, deep;
        for (int i = 0; i < 3; i++)
            s += P(c, t, i)[sa] / 3, y += P(c, t, i)[1] / 3;
        float x = axis == 0 ? a - BOARD_DEPTH : s, z = axis == 0 ? s : a - BOARD_DEPTH;
        if (top_at(c, x, z, &deep) && deep >= y - 0.05f)
            continue;
        if (!grow(c, 3))
            break;
        static const int order[3] = {0, 2, 1};
        c->osrc[c->on / 3] = (uint32_t)(3 * t);
        if (c->flags & HS_RECORD_TILES)
            memset(&c->oshow[c->on / 3], 0, sizeof *c->oshow);
        for (int j = 0; j < 3; j++) {
            hs_vertex *v = &c->ov[c->on];
            hs_colour_src *cs = &c->ocs[c->on];
            *v = c->v[3 * t + order[j]];
            v->nrm[0] = v->nrm[1] = v->nrm[2] = 0;
            v->nrm[axis] = -1.0f, v->nrm[sa] = 1e-6f; /* unpaintable */
            memset(cs, 0, sizeof *cs);
            cs->src[0] = cs->src[1] = cs->src[2] = (uint32_t)(3 * t + order[j]);
            cs->w[0] = 1;
            c->on++;
        }
    }
    return c->oom ? -1 : 0;
}

static uint32_t blend(const hs_vertex *mesh, const hs_colour_src *cs, int lit_here);
static float luminance(uint32_t col);

/* Near light keeps where each vertex stands, but its level follows the solid's
 * top, and a sunlit castle top is far brighter than the castle's own walls; at
 * a map edge nothing darkens it towards the foot either. So each new wall (one
 * plane) is levelled, height step by height step, to the mean brightness its
 * far side gave it there: the far side's blotches along the wall go, its level
 * and its darkening towards the foot stay.
 *
 * Dark tops: dungeon and cave maps paint the tops of their rim walls and towers
 * black (bg175_06, bg112_01, 36 map files), while those walls' faces are lit.
 * Lit from such a top, a new wall came out black, and no levelling brings back
 * a colour of 0. A vertex whose near light is under a quarter of its far light
 * keeps its far side's light instead, and is left out of its row's levelling.
 * Where the far side is dark too (a void floor), it stays dark. */
static void level_light(ctx *c)
{
    int slots = 1;
    while (slots < 2 * c->on + 16)
        slots *= 2;
    long long *key = malloc(sizeof *key * (size_t)slots);
    double *far_sum = calloc((size_t)slots, sizeof *far_sum), *near_sum = calloc((size_t)slots, sizeof *near_sum);
    int *slot = malloc(sizeof(int) * (size_t)(c->on + 1));
    if (!key || !far_sum || !near_sum || !slot) {
        free(key), free(far_sum), free(near_sum), free(slot);
        return;
    }
    for (int i = 0; i < slots; i++)
        key[i] = -1;
    for (int i = 0; i < c->on; i++) {
        slot[i] = -1;
        if (c->ocs[i].scale <= 0)
            continue;
        float far = luminance(blend(c->v, &c->ocs[i], 0)), near = luminance(blend(c->v, &c->ocs[i], 1));
        if (near * 4 < far) {
            c->ocs[i].scale = 0; /* a dark top: keep the far side's light */
            continue;
        }
        const hs_vertex *v = &c->ov[i];
        if (unpaintable(v))
            continue;
        int axis = v->nrm[0] != 0 ? 0 : 2;
        long long k = ((long long)lroundf(v->pos[axis] * 64.0f) + (1 << 20)) * 4096 * 2 +
                      ((long long)lroundf(v->pos[1] / STEP) + 2048) * 2 + (axis ? 1 : 0);
        unsigned long long h = ((unsigned long long)k * 11400714819323198485ull) >> 20;
        int at = (int)(h & (unsigned long long)(slots - 1));
        while (key[at] != -1 && key[at] != k)
            at = (at + 1) & (slots - 1);
        key[at] = k;
        slot[i] = at;
        far_sum[at] += far;
        near_sum[at] += near;
    }
    for (int i = 0; i < c->on; i++) {
        int at = slot[i];
        if (at < 0 || near_sum[at] <= 0)
            continue;
        float k = (float)(far_sum[at] / near_sum[at]);
        c->ocs[i].scale *= k < 0.5f ? 0.5f : k > 2.0f ? 2.0f : k;
    }
    free(key), free(far_sum), free(near_sum), free(slot);
}

/* ---- ticket 19: the user's edits ---- */

/* An edited tile's new triangles are cut again along the triangles of the tile
 * the user chose, each part textured through the one it lies on, exactly as a
 * piece is cut along its far side (emit_piece). They keep their near light; their
 * far light and their draw group come from the new source. A rectangle of the
 * atlas only changes the UVs. */

typedef struct {
    float a, b, c, d, e, f; /* u' = a u + b v + c, v' = d u + e v + f */
} affine;

static void aff_apply(const affine *m, const float in[2], float out[2])
{
    float u = in[0], v = in[1];
    out[0] = m->a * u + m->b * v + m->c;
    out[1] = m->d * u + m->e * v + m->f;
}

static affine aff_inverse(const affine *m)
{
    float det = m->a * m->e - m->b * m->d;
    affine r = {m->e / det, -m->b / det, 0, -m->d / det, m->a / det, 0};
    r.c = -(r.a * m->c + r.b * m->f);
    r.f = -(r.d * m->c + r.e * m->f);
    return r;
}

/* From a place on the edited tile (u along s, v up, both 0..1) to the source
 * tile's own (u, v); pulled in by INSET for a tile of the map, as a laid-over
 * piece is. */
static affine edit_affine(const hs_edit *e, int inset)
{
    affine m = {1, 0, 0, 0, 1, 0};
    if (e->mirror)
        m.a = -1, m.c = 1;
    for (int i = 0; i < (e->turns & 3); i++) { /* (u, v) becomes (v, 1 - u) */
        affine r = {m.d, m.e, m.f, -m.a, -m.b, 1 - m.c};
        m = r;
    }
    if (inset) {
        m.a *= INSET, m.b *= INSET, m.c = 0.5f + (m.c - 0.5f) * INSET;
        m.d *= INSET, m.e *= INSET, m.f = 0.5f + (m.f - 0.5f) * INSET;
    }
    return m;
}

/* A mesh point in the source tile's own (u, v). */
static void src_local(const hs_edit *e, const float *p, float q[2])
{
    if (e->kind == HS_SRC_TOP) {
        q[0] = p[0] - (float)e->src_s, q[1] = p[2] - (float)e->src_k;
    } else {
        int sa = e->src_axis == 0 ? 2 : 0;
        q[0] = p[sa] - (float)e->src_s, q[1] = p[1] / STEP - (float)e->src_k;
    }
}

/* Whether mesh triangle t reaches into the source tile. */
static int in_source(const ctx *c, const hs_edit *e, int t, float *cy)
{
    float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f}, q[2];
    *cy = 0;
    for (int j = 0; j < 3; j++) {
        src_local(e, P(c, t, j), q);
        for (int i = 0; i < 2; i++)
            lo[i] = fminf(lo[i], q[i]), hi[i] = fmaxf(hi[i], q[i]);
        *cy += P(c, t, j)[1] / 3;
    }
    return hi[0] > 1e-4f && lo[0] < 1 - 1e-4f && hi[1] > 1e-4f && lo[1] < 1 - 1e-4f;
}

/* The mesh triangles that paint the source tile; returns how many. A top takes
 * only the uppermost layer over its cell (not the ground under a bridge). */
static int edit_sources(const ctx *c, const hs_edit *e, int *out, int max)
{
    int n = 0;
    float cy[64];
    if (e->kind == HS_SRC_TOP) {
        const grid *g = &c->tops;
        int cx = e->src_s - (int)g->x0, cz = e->src_k - (int)g->z0;
        if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->d)
            return 0;
        int cell = cz * g->w + cx;
        for (int i = g->start[cell]; i < g->start[cell + 1] && n < max && n < 64; i++)
            if (in_source(c, e, g->idx[i], &cy[n]))
                out[n++] = g->idx[i];
        float top = -1e30f;
        for (int i = 0; i < n; i++)
            top = fmaxf(top, cy[i]);
        int m = 0;
        for (int i = 0; i < n; i++)
            if (cy[i] > top - 1.5f * STEP)
                out[m++] = out[i];
        return m;
    }
    if (e->kind != HS_SRC_SIDE || (e->src_axis != 0 && e->src_axis != 2))
        return 0;
    const strip *st = &c->side[e->src_axis ? 1 : 0][e->src_sign > 0 ? 0 : 1];
    int k = e->src_s - (int)st->s0;
    if (k < 0 || k >= st->n)
        return 0;
    for (int i = st->start[k]; i < st->start[k + 1] && n < max && n < 64; i++) {
        int t = st->idx[i];
        if (fabsf(P(c, t, 0)[e->src_axis] - e->src_plane) <= 2e-3f && in_source(c, e, t, &cy[n]))
            out[n++] = t;
    }
    return n;
}

static const hs_edit *edit_base;
static int cmp_edit(const void *x, const void *y)
{
    const hs_edit *a = &edit_base[*(const int *)x], *b = &edit_base[*(const int *)y];
    if (a->axis != b->axis)
        return a->axis - b->axis;
    if (a->s != b->s)
        return a->s < b->s ? -1 : 1;
    if (a->k != b->k)
        return a->k < b->k ? -1 : 1;
    return *(const int *)x - *(const int *)y; /* a later line wins over an earlier one */
}

/* The edit for tile (axis, plane, s, k), or -1. ord holds the edits sorted. */
static int find_edit(const hs_edit *edits, const int *ord, int n, int axis, float plane, int s, int k)
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        const hs_edit *e = &edits[ord[mid]];
        int less = e->axis != axis ? e->axis < axis : e->s != s ? e->s < s : e->k < k;
        if (less)
            lo = mid + 1;
        else
            hi = mid;
    }
    int found = -1;
    for (; lo < n; lo++) {
        const hs_edit *e = &edits[ord[lo]];
        if (e->axis != axis || e->s != s || e->k != k)
            break;
        if (fabsf(e->plane - plane) <= 2e-3f)
            found = ord[lo];
    }
    return found;
}

/* Re-cuts new triangle i (its vertices copied into tri) along the source tile of e. */
static int recut(ctx *c, const hs_vertex *tri, const hs_edit *e, const int *srcs, int nsrc)
{
    int axis = e->axis, sa = axis == 0 ? 2 : 0;
    float plane = tri[0].pos[axis];
    affine m = edit_affine(e, 1), mi = aff_inverse(&m);
    float tq[3][2];
    for (int j = 0; j < 3; j++) {
        float tl[2] = {tri[j].pos[sa] - (float)e->s, tri[j].pos[1] / STEP - (float)e->k};
        aff_apply(&m, tl, tq[j]);
    }
    for (int k = 0; k < nsrc; k++) {
        int t = srcs[k];
        float sl[3][2];
        for (int j = 0; j < 3; j++)
            src_local(e, P(c, t, j), sl[j]);
        float orient = poly_area((const float (*)[2])sl, 3) > 0 ? 1.0f : -1.0f;
        float a[16][2], b[16][2];
        int n = 3;
        memcpy(a, tq, sizeof tq);
        for (int ed = 0; ed < 3 && n >= 3; ed++) {
            n = clip_line((const float (*)[2])a, n, sl[ed], sl[(ed + 1) % 3], orient, b);
            if (n > 13)
                n = 0;
            memcpy(a, b, sizeof(float[2]) * (size_t)n);
        }
        if (n < 3 || fabsf(poly_area((const float (*)[2])a, n)) < 1e-6f)
            continue;
        if (!grow(c, 3 * (n - 2)))
            return -1;
        hs_vertex fan[16];
        hs_colour_src fcs[16];
        float pts[16][2];
        for (int i = 0; i < n; i++) {
            float tl[2], w[3] = {1, 0, 0};
            aff_apply(&mi, a[i], tl);
            float s = (float)e->s + tl[0], y = ((float)e->k + tl[1]) * STEP;
            pts[i][0] = s, pts[i][1] = y;
            bary(sl[0], sl[1], sl[2], a[i], w);
            hs_vertex *o = &fan[i];
            memset(o, 0, sizeof *o);
            o->pos[axis] = plane, o->pos[sa] = s, o->pos[1] = y, o->nrm[axis] = -1.0f;
            float sum = 0;
            for (int j = 0; j < 3; j++) {
                o->uv[0] += w[j] * c->v[3 * t + j].uv[0];
                o->uv[1] += w[j] * c->v[3 * t + j].uv[1];
                fcs[i].src[j] = (uint32_t)(3 * t + j);
                fcs[i].w[j] = w[j] < 0 ? 0 : w[j];
                sum += fcs[i].w[j];
            }
            for (int j = 0; j < 3; j++)
                fcs[i].w[j] = sum > 0 ? fcs[i].w[j] / sum : (j == 0);
            near_light(c, axis, plane, s, y, &fcs[i]);
            o->colour = c->v[3 * t].colour;
        }
        c->cur_show = *e;
        emit_poly(c, axis, (const float (*)[2])pts, fan, fcs, n, (uint32_t)(3 * t));
    }
    return 0;
}

static int apply_edits(ctx *c, const hs_edit *edits, int n, hs_faces *out)
{
    int nt = c->on / 3, rc = -1;
    int *ord = malloc(sizeof(int) * (size_t)n);
    char *used = calloc((size_t)n, 1), *drop = calloc((size_t)nt + 1, 1);
    if (!ord || !used || !drop)
        goto done;
    for (int i = 0; i < n; i++)
        ord[i] = i;
    edit_base = edits;
    qsort(ord, (size_t)n, sizeof *ord, cmp_edit);
    for (int i = 0; i < nt; i++) {
        hs_vertex tri[3];
        memcpy(tri, &c->ov[3 * i], sizeof tri);
        if (unpaintable(&tri[0]))
            continue; /* a board's other side: no tile the editor can name (ticket 33) */
        int axis = tri[0].nrm[0] != 0 ? 0 : 2, sa = axis == 0 ? 2 : 0;
        float cs = (tri[0].pos[sa] + tri[1].pos[sa] + tri[2].pos[sa]) / 3;
        float cy = (tri[0].pos[1] + tri[1].pos[1] + tri[2].pos[1]) / 3;
        int ei = find_edit(edits, ord, n, axis, tri[0].pos[axis], (int)floorf(cs), (int)floorf(cy / STEP));
        if (ei < 0)
            continue;
        const hs_edit *e = &edits[ei];
        if (e->kind == HS_SRC_RECT) { /* a rectangle of the atlas: new UVs only */
            affine m = edit_affine(e, 0);
            for (int j = 0; j < 3; j++) {
                float tl[2] = {tri[j].pos[sa] - (float)e->s, tri[j].pos[1] / STEP - (float)e->k}, q[2];
                aff_apply(&m, tl, q);
                c->ov[3 * i + j].uv[0] = e->rect[0] + q[0] * (e->rect[2] - e->rect[0]);
                c->ov[3 * i + j].uv[1] = e->rect[3] - q[1] * (e->rect[3] - e->rect[1]);
            }
            if (c->flags & HS_RECORD_TILES)
                c->oshow[i] = *e, c->oshow[i].axis = axis;
            used[ei] = 1;
            continue;
        }
        int srcs[64];
        int nsrc = edit_sources(c, e, srcs, 64);
        if (nsrc == 0)
            continue; /* nothing there to copy: the generator's tile stays */
        if (recut(c, tri, e, srcs, nsrc) < 0)
            goto done;
        drop[i] = 1, used[ei] = 1;
    }
    int w = 0; /* drop the re-cut triangles, keep the rest in order */
    for (int i = 0; i < c->on / 3; i++) {
        if (i < nt && drop[i])
            continue;
        if (w != i) {
            memmove(&c->ov[3 * w], &c->ov[3 * i], 3 * sizeof *c->ov);
            memmove(&c->ocs[3 * w], &c->ocs[3 * i], 3 * sizeof *c->ocs);
            c->osrc[w] = c->osrc[i];
            if (c->flags & HS_RECORD_TILES)
                c->oshow[w] = c->oshow[i];
        }
        w++;
    }
    c->on = 3 * w;
    for (int i = 0; i < n; i++)
        out->edited += used[i], out->missed += !used[i];
    rc = 0;
done:
    free(ord), free(used), free(drop);
    return rc;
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
    hs_edit *show = c->oshow ? malloc(sizeof *show * (size_t)(nt + 1)) : NULL;
    if (!ord || !v || !cs || !src || (c->oshow && !show)) {
        free(ord), free(v), free(cs), free(src), free(show);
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
        if (show)
            show[i] = c->oshow[ord[i]];
    }
    free(ord), free(c->ov), free(c->ocs), free(c->osrc), free(c->oshow);
    c->ov = v, c->ocs = cs, c->osrc = src, c->oshow = show;
    return 0;
}

/* ---- public ---- */

static float luminance(uint32_t col)
{
    return 0.30f * (float)((col >> 16) & 0xff) + 0.59f * (float)((col >> 8) & 0xff) + 0.11f * (float)(col & 0xff);
}

int hs_build(const hs_vertex *mesh, int count, int flags, hs_faces *out)
{
    return hs_build_edited(mesh, count, flags, NULL, 0, out);
}

int hs_build_edited(const hs_vertex *mesh, int count, int flags, const hs_edit *edits, int nedits, hs_faces *out)
{
    memset(out, 0, sizeof *out);
    ctx c;
    memset(&c, 0, sizeof c);
    c.v = mesh;
    c.flags = flags;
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

    /* How the baked light falls: the mean brightness of +x and +z sides
     * against the tops'. */
    double lum[3] = {0, 0, 0}, num[3] = {0, 0, 0};
    for (int t = 0; t < c.tris; t++) {
        const float *n = N(&c, t);
        int k = n[1] > UP_MIN ? 1 : n[0] >= SIDE_MIN ? 0 : n[2] >= SIDE_MIN ? 2 : -1;
        if (k < 0)
            continue;
        for (int i = 0; i < 3; i++)
            lum[k] += luminance(mesh[3 * t + i].colour), num[k]++;
    }
    for (int k = 0; k < 3; k += 2) {
        c.light[k] = num[k] > 0 && num[1] > 0 && lum[1] > 0 ? (float)((lum[k] / num[k]) / (lum[1] / num[1])) : 1.0f;
        if (c.light[k] > 1.5f)
            c.light[k] = 1.5f;
    }

    int rc = -1;
    if (build_grid(&c, ups, nups) < 0 || find_partial_cells(&c) < 0)
        goto done;
    for (int a = 0; a < 2; a++)
        for (int s = 0; s < 2; s++)
            if (build_strip(&c, &c.side[a][s], a == 0 ? 0 : 2, s == 0 ? 1 : -1) < 0)
                goto done;
    if (build_tiles(&c) < 0)
        goto done;
    if (build_axis(&c, 0, ups, nups) < 0 || build_axis(&c, 2, ups, nups) < 0 || build_boards(&c) < 0)
        goto done;
    if (nedits > 0 && apply_edits(&c, edits, nedits, out) < 0)
        goto done;
    level_light(&c);
    if (sort_output(&c) < 0)
        goto done;
    out->v = c.ov, out->cs = c.ocs, out->src_first = c.osrc, out->shows = c.oshow, out->count = c.on;
    c.ov = NULL, c.ocs = NULL, c.osrc = NULL, c.oshow = NULL;
    rc = 0;
done:
    out->stats = c.st;
    free(ups);
    free(c.tops.start), free(c.tops.idx), free(c.tops.part), free(c.tops.outx), free(c.tops.outz);
    free(c.tile);
    for (int a = 0; a < 2; a++)
        for (int s = 0; s < 2; s++)
            free(c.side[a][s].start), free(c.side[a][s].idx);
    free(c.ov), free(c.ocs), free(c.osrc), free(c.oshow);
    return rc;
}

static uint32_t blend(const hs_vertex *mesh, const hs_colour_src *cs, int lit_here)
{
    float ch[4] = {0, 0, 0, 0};
    if (lit_here && cs->scale > 0) {
        for (int i = 0; i < 6; i++) {
            if (cs->lw[i] <= 0)
                continue;
            uint32_t col = mesh[cs->lit[i]].colour;
            for (int k = 0; k < 4; k++)
                ch[k] += cs->lw[i] * (float)((col >> (8 * k)) & 0xff);
        }
        for (int k = 0; k < 3; k++) /* BGR darkened; alpha (it tracks height) as it is */
            ch[k] *= cs->scale;
    } else {
        for (int i = 0; i < 3; i++) {
            uint32_t col = mesh[cs->src[i]].colour;
            for (int k = 0; k < 4; k++)
                ch[k] += cs->w[i] * (float)((col >> (8 * k)) & 0xff);
        }
    }
    uint32_t out = 0;
    for (int k = 0; k < 4; k++) {
        int b = (int)(ch[k] + 0.5f);
        out |= (uint32_t)(b < 0 ? 0 : b > 255 ? 255 : b) << (8 * k);
    }
    return out;
}

void hs_update_colours(const hs_vertex *mesh, hs_faces *f, int lit_here)
{
    for (int i = 0; i < f->count; i++)
        f->v[i].colour = blend(mesh, &f->cs[i], lit_here);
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
    free(f->v), free(f->cs), free(f->src_first), free(f->shows);
    memset(f, 0, sizeof *f);
}

uint32_t hs_mesh_sum(const hs_vertex *v, int count)
{
    uint32_t h = 2166136261u;
    int step = count / 64 + 1;
    for (int i = 0; i < count; i += step) {
        const uint8_t *p = (const uint8_t *)v[i].pos;
        for (int k = 0; k < 12; k++)
            h = (h ^ p[k]) * 16777619u;
    }
    return h;
}

/* ---- the edits file (ticket 19) ---- */

/* A decimal number, whatever the C locale says the decimal point is. */
static int read_num(const char *t, float *out)
{
    int neg = 0, digits = 0;
    double v = 0, scale = 1;
    if (*t == '-' || *t == '+')
        neg = *t++ == '-';
    for (; *t >= '0' && *t <= '9'; t++, digits++)
        v = v * 10 + (*t - '0');
    if (*t == '.')
        for (t++; *t >= '0' && *t <= '9'; t++, digits++)
            v += (*t - '0') * (scale /= 10);
    if (!digits || *t)
        return 0;
    *out = (float)(neg ? -v : v);
    return 1;
}

static int read_int(const char *t, int *out)
{
    float f;
    if (!read_num(t, &f) || f != floorf(f) || fabsf(f) > 1e6f)
        return 0;
    *out = (int)f;
    return 1;
}

/* "+x", "-z", ...: an axis (0 or 2) and a sign. */
static int read_face(const char *t, int *axis, int *sign)
{
    if ((t[0] != '+' && t[0] != '-') || (t[1] != 'x' && t[1] != 'z') || t[2])
        return 0;
    *sign = t[0] == '+' ? 1 : -1;
    *axis = t[1] == 'x' ? 0 : 2;
    return 1;
}

static int parse_edit(char **tok, int nt, hs_edit *e)
{
    int sign;
    memset(e, 0, sizeof *e);
    if (nt < 5 || !read_face(tok[0], &e->axis, &sign) || sign != -1 || !read_num(tok[1], &e->plane) ||
        !read_int(tok[2], &e->s) || !read_int(tok[3], &e->k))
        return 0;
    int i = 5;
    if (!strcmp(tok[4], "side")) {
        e->kind = HS_SRC_SIDE;
        if (nt < 9 || !read_face(tok[5], &e->src_axis, &e->src_sign) || !read_num(tok[6], &e->src_plane) ||
            !read_int(tok[7], &e->src_s) || !read_int(tok[8], &e->src_k))
            return 0;
        i = 9;
    } else if (!strcmp(tok[4], "top")) {
        e->kind = HS_SRC_TOP;
        if (nt < 7 || !read_int(tok[5], &e->src_s) || !read_int(tok[6], &e->src_k))
            return 0;
        i = 7;
    } else if (!strcmp(tok[4], "rect")) {
        e->kind = HS_SRC_RECT;
        if (nt < 9)
            return 0;
        for (int j = 0; j < 4; j++)
            if (!read_num(tok[5 + j], &e->rect[j]))
                return 0;
        i = 9;
    } else {
        return 0;
    }
    for (; i < nt; i++) {
        if (!strcmp(tok[i], "m"))
            e->mirror = 1;
        else if (tok[i][0] == 'r' && tok[i][1] >= '1' && tok[i][1] <= '3' && !tok[i][2])
            e->turns = tok[i][1] - '0';
        else
            return 0;
    }
    return 1;
}

int hs_parse_edits(const char *text, int count, uint32_t sum, hs_edit **edits, int *meshes, int *matched,
                   int *story_room, int *bad_line)
{
    *edits = NULL, *meshes = 0, *matched = 0, *bad_line = 0;
    if (story_room)
        *story_room = 0;
    int n = 0, cap = 0, line = 0;
    const char *p = text;
    while (*p) {
        line++;
        const char *start = p, *end = strchr(p, '\n');
        if (!end)
            end = p + strlen(p);
        char buf[256], *tok[16];
        size_t len = (size_t)(end - start);
        p = *end ? end + 1 : end;
        if (len >= sizeof buf)
            goto bad;
        memcpy(buf, start, len);
        buf[len] = 0;
        char *hash = strchr(buf, '#');
        if (hash)
            *hash = 0;
        int nt = 0;
        for (char *t = buf; *t && nt < 16;) {
            while (*t == ' ' || *t == '\t' || *t == '\r')
                *t++ = 0;
            if (!*t)
                break;
            tok[nt++] = t;
            while (*t && *t != ' ' && *t != '\t' && *t != '\r')
                t++;
        }
        if (!nt)
            continue;
        if (!strcmp(tok[0], "mesh")) { /* one per mesh the file serves: the same map under several (ticket 24) */
            char *e1;
            int mcount;
            if (nt != 3 || !read_int(tok[1], &mcount))
                goto bad;
            unsigned long v = strtoul(tok[2], &e1, 16);
            if (*e1 || !*tok[2])
                goto bad;
            (*meshes)++;
            if (mcount == count && (uint32_t)v == sum)
                *matched = 1;
            continue;
        }
        if (!strcmp(tok[0], "done") && nt == 1)
            continue; /* the editor's mark that the user finished this mesh; nothing to build */
        if (!strcmp(tok[0], "holes"))
            continue; /* the user's mark that this mesh has holes or missing pieces to fix, with an optional note */
        if (!strcmp(tok[0], "story") && nt == 2 && !strcmp(tok[1], "room")) {
            if (story_room) /* story-rooms.txt (ticket 40): these meshes get no Hidden Sides */
                *story_room = 1;
            continue;
        }
        if (n == cap) {
            cap = cap ? 2 * cap : 64;
            hs_edit *grown = realloc(*edits, sizeof **edits * (size_t)cap);
            if (!grown) {
                free(*edits), *edits = NULL;
                return -1;
            }
            *edits = grown;
        }
        if (!parse_edit(tok, nt, &(*edits)[n]))
            goto bad;
        n++;
    }
    return n;
bad:
    free(*edits), *edits = NULL;
    *bad_line = line;
    return -1;
}

/* A number as short as it can be written, to 4 decimals. */
static int put_num(char *buf, int size, float v)
{
    int n = snprintf(buf, (size_t)size, "%.4f", (double)v);
    if (n <= 0 || n >= size)
        return n;
    for (int i = 0; i < n; i++)
        if (buf[i] == ',')
            buf[i] = '.'; /* whatever the locale */
    while (n > 1 && buf[n - 1] == '0')
        buf[--n] = 0;
    if (buf[n - 1] == '.')
        buf[--n] = 0;
    if (!strcmp(buf, "-0"))
        strcpy(buf, "0"), n = 1;
    return n;
}

int hs_format_edit(const hs_edit *e, char *buf, int size)
{
    char a[32], b[32], r[4][32];
    put_num(a, sizeof a, e->plane);
    int n;
    if (e->kind == 0) /* a face with no tile of its own (a board's other side, ticket 33): a comment line */
        return snprintf(buf, (size_t)size, "#");
    if (e->kind == HS_SRC_SIDE) {
        put_num(b, sizeof b, e->src_plane);
        n = snprintf(buf, (size_t)size, "-%c %s %d %d side %c%c %s %d %d", e->axis ? 'z' : 'x', a, e->s, e->k,
                     e->src_sign > 0 ? '+' : '-', e->src_axis ? 'z' : 'x', b, e->src_s, e->src_k);
    } else if (e->kind == HS_SRC_TOP) {
        n = snprintf(buf, (size_t)size, "-%c %s %d %d top %d %d", e->axis ? 'z' : 'x', a, e->s, e->k, e->src_s,
                     e->src_k);
    } else {
        for (int i = 0; i < 4; i++)
            put_num(r[i], sizeof r[i], e->rect[i]);
        n = snprintf(buf, (size_t)size, "-%c %s %d %d rect %s %s %s %s", e->axis ? 'z' : 'x', a, e->s, e->k, r[0],
                     r[1], r[2], r[3]);
    }
    if (n > 0 && n < size && e->mirror)
        n += snprintf(buf + n, (size_t)(size - n), " m");
    if (n > 0 && n < size && (e->turns & 3))
        n += snprintf(buf + n, (size_t)(size - n), " r%d", e->turns & 3);
    return n;
}
