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
#define CUT_ROWS 3       /* ticket 34 round 3: the rows of a hanging column the game cuts out (mark_cut) */

/* Ticket 34: a floating map's base, as the user accepted it on 2026-12-07 (round 8).
 * The rule was built up over prototype rounds 3 to 8, each a bit of a mode word;
 * these are the bits round 8 runs with (the ticket's "Round 5" to "Round 8" say
 * what each does). The others are trials that were dropped: their branches are
 * dead code the compiler leaves out, kept so the source still reads as the
 * prototype that was checked. */
static int t34_mode(void) { return 29353984; } /* rounds 3-6 (4188160), round 7's backings (8388608) and lids (16777216) */
#define T34_MODE t34_mode()
#define R8_MODE 31        /* round 8: flat base, exact front fill, whole tiles, no rock points on the base, closed behind them */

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
    unsigned char fringe;  /* ticket 34: the lowest tile of a floating map's fringe (its foot on nothing) */
    unsigned char cut;     /* ticket 34, round 3: within CUT_ROWS of the foot of a column hanging on nothing,
                              on a floating map: the rock points, painted as cut-outs (see-through texels) */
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
    float *bot;       /* ticket 34: per grid cell, the underside of the solid under its top (the ground on
                         a map that stands on the ground); NaN where there is no top */
    float float_foot; /* ticket 34: the span being emitted ends on nothing at this underside, or NaN */
    int t34_fringe, t34_cells, t34_cut, t34_under, t34_capped;
    float t34_hang;
    int floats;       /* round 3: the map floats (build_bottoms) */
    float t34_typ;    /* round 3: the map's usual fringe thickness */
    int stair;        /* ticket 59: one of the twelve sky maps that hang as a floating staircase (stair_map) */
    float stair_hang; /* ticket 59: how far each of their columns hangs under its top (stair_depth) */
    unsigned char *stair_cut; /* ticket 59: per cell, 1 where the depth clamp or the pillar rule raised its underside */
    float *sfoot;     /* ticket 59, staircase maps: per cell and front side (2 * cell + 0 for +x, 1 for +z), the
                         lowest point of the game's side on it (stair_feet); +inf where it has none */
    int t34_closed;   /* round 3: cells raised so their front sides stay closed */
    int t34_opaque;   /* round 3: pieces given a solid tile in place of a cut-out one */
    /* round 4: blocks closed by front faces (+x, +z) */
    float face_sign;  /* -1: the usual -a faces; +1: a front face being emitted */
    float *ffoot[2];  /* per cell, per front side (0 = +x, 1 = +z): the game's side ends here (NaN: closed) */
    float *fback[2];  /* ... and the top of the backing behind its cut-out rows (NaN: none) */
    float *ufoot[2], *ulo[2]; /* round 5: the upper band, from the lower neighbour's top up to the game's side left */
    int t34_backs, t34_back_open;
    int t34_fronts, t34_front_pieces, t34_raised;
    int front_wedge, t34_tips;    /* the front face being emitted has a sloping top (under a diagonal foot) */
    int *offax, noffax; /* round 4: off-axis side triangles (rounded corners), for stock_covers */
    unsigned char *alpha; /* round 4 prototype: the atlas's alpha (2048 x 1024), T34_ALPHA=FILE.rgba */
    float t34_front_area, t34_raised_area;
    /* round 5: drawn only on turned views. hid: per stock triangle, hidden on a turned view */
    unsigned char *hid;
    unsigned char *holey; /* round 5: per stock triangle, its texture has cut-out texels (from the atlas's alpha) */
    int r5_hidden, r5_raised, r5_holey, r6_offax, r6_tops, r6_holey, r6_smoothed, r6_feet, r7_backs, r7_back_tris, r7_lids, r7_skirts, r7_shut, r7_rounds, r7_ledges, r7_lid_open, r7_closed, r7_ledge_solid, r7_opaque;
    /* output under construction */
    hs_vertex *ov;
    hs_colour_src *ocs;
    uint32_t *osrc;
    hs_edit *oshow;   /* per new triangle, with HS_RECORD_TILES: what it shows (ticket 19) */
    hs_edit cur_show; /* ... for the piece being emitted */
    int on, ocap;
    hs_stats st;
    int oom;
    signed char *opaque; /* tri_opaque's answers per triangle, 2 until asked; NULL: not kept */
    int solid_only;      /* ticket 46: the tile pickers take only tiles with no cut-out texel (see emit_piece) */
    int span_foot;       /* ticket 46: the piece being emitted is its span's lowest (see piece_holes) */
    int *slant[2], nslant[2]; /* ticket 46: per axis (x, z), the game's off-axis sides facing +a (rounded corners) */
    int *partner[2]; /* tile_partner's answers per axis (x, z) and triangle, -2 until asked; NULL: not kept */
    /* ticket 48: the user's cuts of a floating map's base (HS_BASE edits) */
    const hs_edit *edits;
    int nedits;
    char *cut_used;      /* per edit: a cut that found its cell on the base */
    unsigned char *cut_cell; /* per grid cell: 1 where a cut raised the block (NULL: no cut did) */
    float *cut_top;      /* ... and per grid cell its top, as the base reads it (with cut_cell) */
    hs_base_cell *base;  /* with HS_RECORD_TILES: each cell of the base, for the editor */
    int base_cells;
    int *round, nround; /* ticket 46, round 2: the game's off-axis sides (rounded corners), with lid */
    signed char *holed; /* ticket 46, round 2: per triangle, 1 if some texel of it is cut out, 2 until asked; with lid */
    signed char *lid; /* ticket 46, round 2: per triangle, 1 if it is a top the atlas cuts out whole (is_lid), 2 until
                         asked; NULL on a floating map or without the cut-out mask (the walls read every top) */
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


/* ---- ticket 34: floating maps' undersides ---- */

static int cmp_float(const void *a, const void *b);

/* The grid cell at (x, z), or -1. */
static int cell_at(const ctx *c, float x, float z)
{
    const grid *g = &c->tops;
    int cx = (int)floorf(x - g->x0), cz = (int)floorf(z - g->z0);
    return cx < 0 || cz < 0 || cx >= g->w || cz >= g->d ? -1 : cz * g->w + cx;
}

/* The underside of each cell's solid. The game's own sides that end on nothing
 * (a floating map's rock fringe: nothing in front of their foot, or only
 * something standing higher than them) give the underside of the cell they
 * close. On a map that stands on the ground those all reach the ground.
 * Elsewhere the underside is read from the cells in front (+x, +z): the
 * shallower of the two, so that seen from the front nothing of this cell hangs
 * below the fringe in front of it (the game shows sky there), and kept a step
 * under the cell's own top. */
/* Round 3: does the ray from p along d meet a map triangle other than skip?
 * (Moller-Trumbore, both sides.) */
static int ray_hits(const ctx *c, const float p[3], const float d[3], int skip)
{
    for (int t = 0; t < c->tris; t++) {
        if (t == skip)
            continue;
        const float *a = P(c, t, 0), *b = P(c, t, 1), *e = P(c, t, 2);
        float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {e[0] - a[0], e[1] - a[1], e[2] - a[2]};
        float h[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
        float det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
        if (fabsf(det) < 1e-9f)
            continue;
        float inv = 1.0f / det, sv[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
        float u = inv * (sv[0] * h[0] + sv[1] * h[1] + sv[2] * h[2]);
        if (u < 0 || u > 1)
            continue;
        float q[3] = {sv[1] * e1[2] - sv[2] * e1[1], sv[2] * e1[0] - sv[0] * e1[2], sv[0] * e1[1] - sv[1] * e1[0]};
        float v = inv * (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]);
        if (v < 0 || u + v > 1)
            continue;
        if (inv * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) > 1e-3f)
            return 1;
    }
    return 0;
}

/* Round 3: is stock side triangle t seen in the game, near its foot, from a
 * Quarter Angle that faces it (+x sides at 0 and 90 degrees, +z sides at 0
 * and 270), with only the map's own mesh in the way? A side hidden behind the
 * map from every angle that can see it is the inside of the model: it needs no
 * rock behind it. */
static int seen_at_foot(const ctx *c, int t)
{
    const float *n = N(c, t);
    int axis = n[0] >= SIDE_MIN ? 0 : 2;
    /* towards the camera: -forward; forward at 0 degrees is (-1, -sqrt(2)*0.577..., -1) normalised */
    float k = 0.6123724f, ky = 0.5f;
    float dirs[2][3] = {{k, ky, k}, {axis == 0 ? k : -k, ky, axis == 0 ? -k : k}};
    float lo = 1e30f;
    for (int i = 0; i < 3; i++)
        lo = fminf(lo, P(c, t, i)[1]);
    for (int i = 0; i < 4; i++) {
        /* the three corners pulled in, and the centre, kept near the foot */
        float p[3] = {0, 0, 0};
        for (int j = 0; j < 3; j++) {
            float w = i == 3 ? 1.0f / 3 : j == i ? 0.8f : 0.1f;
            for (int a = 0; a < 3; a++)
                p[a] += w * P(c, t, j)[a];
        }
        if (p[1] > lo + STEP)
            continue;
        p[axis] += 2e-3f;
        for (int v = 0; v < 2; v++)
            if (!ray_hits(c, p, dirs[v], t))
                return 1;
    }
    return 0;
}

/* Round 3 analysis (T34_CHECK): is a stock +a face on the cell's +a side, between the cell's own
 * a-range, covering (s, y)? */
static int stock_covers(const ctx *c, int axis, float edge, float s, float y)
{
    const strip *st = &c->side[axis ? 1 : 0][0];
    int sa = axis == 0 ? 2 : 0, k = (int)floorf(s - st->s0);
    if (k < 0 || k >= st->n)
        return 0;
    for (int i = st->start[k]; i < st->start[k + 1]; i++) {
        int t = st->idx[i];
        float pa = P(c, t, 0)[axis];
        if (pa < edge - 1 + EPS_PLANE || pa > edge + EPS_PLANE || (c->hid && c->hid[t]))
            continue;
        float a[2] = {P(c, t, 0)[sa], P(c, t, 0)[1]}, b[2] = {P(c, t, 1)[sa], P(c, t, 1)[1]},
              d[2] = {P(c, t, 2)[sa], P(c, t, 2)[1]}, q[2] = {s, y}, w[3];
        if (bary(a, b, d, q, w) && inside(w))
            return 1;
    }
    /* Off-axis sides (a tower's rounded corner) facing +a enough. */
    for (int ti = 0; ti < (c->offax ? c->noffax : c->tris); ti++) {
        int t = c->offax ? c->offax[ti] : ti;
        const float *n = N(c, t);
        if (fabsf(n[1]) > 0.3f || n[axis] < 0.3f || n[axis] >= SIDE_MIN || (c->hid && c->hid[t]))
            continue;
        float lo = 1e30f, hi = -1e30f;
        for (int i = 0; i < 3; i++)
            lo = fminf(lo, P(c, t, i)[axis]), hi = fmaxf(hi, P(c, t, i)[axis]);
        if (hi < edge - 1 + EPS_PLANE || lo > edge + EPS_PLANE)
            continue;
        float a[2] = {P(c, t, 0)[sa], P(c, t, 0)[1]}, b[2] = {P(c, t, 1)[sa], P(c, t, 1)[1]},
              d[2] = {P(c, t, 2)[sa], P(c, t, 2)[1]}, q[2] = {s, y}, w[3];
        if (bary(a, b, d, q, w) && inside(w))
            return 1;
    }
    return 0;
}

#define CLOSE_GAP 1e30f
/* Round 3: how far down the stock sides close the +a side of a cell from y = from: the lowest
 * height down to which every sample (at the cell's middle and a fifth in from each end) is
 * covered. */
static float stock_floor(const ctx *c, int axis, float edge, float s0, float from)
{
    /* Down from `from`, through gaps of up to CLOSE_GAP (a window between a
     * walkway's fringe and the top of the cliff behind it, which the stock
     * leaves open too), to the foot of the last covered stretch. */
    float y = from, last = from, gap = 0;
    for (int guard = 0; guard < 8192 && y > c->ground - STEP; guard++) {
        float q = y - STEP / 16;
        if (stock_covers(c, axis, edge, s0 + 0.5f, q))
            gap = 0, last = y - STEP / 8;
        else if ((gap += STEP / 8) > CLOSE_GAP)
            break;
        y -= STEP / 8;
    }
    return last;
}

/* ---- round 4: front faces hidden from the stock camera ---- */

static void mark_cut(ctx *c);

/* Does the ray from p towards the stock camera (Yaw Offset 0: along +x, +y, +z,
 * the camera looks down 30 degrees) meet a stock triangle that the stock camera
 * draws (it faces that camera) and that is solid there (not a fringe tile the
 * game paints with cut-out rock points, mark_cut)? */
static const float TO_CAM[3] = {0.6123724f, 0.5f, 0.6123724f};
static int hidden_point(const ctx *c, const float p[3])
{
    for (int t = 0; t < c->tris; t++) {
        const float *n = N(c, t);
        if (n[0] * TO_CAM[0] + n[1] * TO_CAM[1] + n[2] * TO_CAM[2] < 0.05f || (!c->alpha && c->tile[t].cut))
            continue;
        const float *a = P(c, t, 0), *b = P(c, t, 1), *e = P(c, t, 2);
        /* quick reject: the triangle must lie towards the camera from p */
        if (a[0] + a[2] < p[0] + p[2] - 1e-3f && b[0] + b[2] < p[0] + p[2] - 1e-3f && e[0] + e[2] < p[0] + p[2] - 1e-3f)
            continue;
        const float *d = TO_CAM;
        float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {e[0] - a[0], e[1] - a[1], e[2] - a[2]};
        float h[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
        float det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
        if (fabsf(det) < 1e-9f)
            continue;
        float inv = 1.0f / det, sv[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
        float u = inv * (sv[0] * h[0] + sv[1] * h[1] + sv[2] * h[2]);
        if (u < -1e-4f || u > 1 + 1e-4f)
            continue;
        float q[3] = {sv[1] * e1[2] - sv[2] * e1[1], sv[2] * e1[0] - sv[0] * e1[2], sv[0] * e1[1] - sv[1] * e1[0]};
        float v = inv * (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]);
        if (v < -1e-4f || u + v > 1 + 1e-4f)
            continue;
        if (inv * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) <= 1e-2f)
            continue;
        if (c->alpha) { /* solid there: no cut-out texel within a texel of the hit */
            const hs_vertex *vv = &c->v[3 * t];
            float tu = (1 - u - v) * vv[0].uv[0] + u * vv[1].uv[0] + v * vv[2].uv[0];
            float tv = (1 - u - v) * vv[0].uv[1] + u * vv[1].uv[1] + v * vv[2].uv[1];
            int ux = (int)floorf(tu * 2048), vy = (int)floorf(tv * 1024), open = 0;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int x = ux + dx, y = vy + dy;
                    x = x < 0 ? 0 : x > 2047 ? 2047 : x, y = y < 0 ? 0 : y > 1023 ? 1023 : y;
                    open |= c->alpha[(size_t)y * 2048 + (size_t)x] == 0;
                }
            if (open)
                continue;
        }
        return 1;
    }
    return 0;
}

/* The game's side on a cell's +a edge, as an outline: at NOUT points across
 * the cell, how far down it closes the edge from `from` (through windows, as
 * stock_floor), found to a thousandth of a unit. A sloping foot (half a tile
 * cut on the diagonal) is followed exactly, so a front face below it neither
 * overlaps it nor leaves a slit. */
#define NOUT 9
static float out_s(float s0, int j) { return s0 + (j == 0 ? 1e-3f : j == NOUT - 1 ? 1 - 1e-3f : (float)j / (NOUT - 1)); }
static float stock_floor_at(const ctx *c, int axis, float edge, float s, float from)
{
    float h = STEP / 16, last = NAN;
    for (float y = from - h / 2; y > c->ground - STEP; y -= h)
        if (stock_covers(c, axis, edge, s, y))
            last = y;
    if (last != last)
        return from;
    float lo = last - h, hi = last;
    for (int i = 0; i < 12; i++) {
        float mid = (lo + hi) / 2;
        if (stock_covers(c, axis, edge, s, mid))
            hi = mid;
        else
            lo = mid;
    }
    return hi;
}

/* Is the part of the band [y0, y1] below the outline f (NOUT values) hidden
 * from the stock camera everywhere? Sampled at the outline's points across and
 * every 1/8 step up, from just in front of the face. */
static int hidden_band(const ctx *c, int axis, float edge, float s0, const float *f, float y0, float y1)
{
    int sa = axis == 0 ? 2 : 0;
    /* a margin of 0.03 (two pixels or so) round the face, below and at its ends */
    for (float y = y0 - 0.03f; y <= y1 - 0.004f + 1e-6f; y += STEP / 12) {
        for (int j = 0; j <= 32; j++) {
            float p[3], u = -0.03f + 1.06f * (float)j / 32, fu;
            p[axis] = edge + 2e-3f;
            p[sa] = s0 + u;
            p[1] = fminf(y, y1 - 0.005f);
            { /* the outline there, interpolated */
                float x = fminf(fmaxf(u, 0), 1) * (NOUT - 1);
                int k = (int)x < NOUT - 1 ? (int)x : NOUT - 2;
                fu = f[k] + (f[k + 1] - f[k]) * (x - (float)k);
            }
            if (p[1] > fu - 0.005f)
                continue;
            if (!hidden_point(c, p))
                return 0;
        }
    }
    return 1;
}

/* How low a front face on that edge may reach, down from the outline's top
 * towards b, staying hidden from the stock camera: quarter steps. */
static float hidden_floor(const ctx *c, int axis, float edge, float s0, const float *f, float b)
{
    float y = -1e30f;
    for (int j = 0; j < NOUT; j++)
        y = fmaxf(y, f[j]);
    while (y > b + MIN_DROP) {
        float y0 = fmaxf(b, y - STEP / 4);
        if (!hidden_band(c, axis, edge, s0, f, y0, y))
            break;
        y = y0;
    }
    return y;
}

/* Is a backing a hundredth inside the edge, [y0, y1] across the cell, hidden
 * from the stock camera? The game's side in front of it hides it only where
 * that side is solid (the alpha test in hidden_point). */
#define BACK_IN 0.01f
static int hidden_back(const ctx *c, int axis, float edge, float s0, float y0, float y1)
{
    int sa = axis == 0 ? 2 : 0;
    for (float y = y0 - 0.03f; y <= y1 + 1e-6f; y += STEP / 12)
        for (int j = 0; j <= 32; j++) {
            float p[3];
            p[axis] = edge - BACK_IN + 2e-3f;
            p[sa] = s0 - 0.03f + 1.06f * (float)j / 32;
            p[1] = fminf(y, y1 - 0.003f);
            if (!hidden_point(c, p))
                return 0;
        }
    return 1;
}


/* ---- round 5: the island as seen turned (drawn only when the view is turned) ----
 *
 * On a turned view the mod draws the game's mesh without the pieces that hang
 * below the island's body (c->hid) and closes every cell's block on all four
 * sides. At Yaw Offset 0 it draws the game's mesh alone, as the game does. */

#define R5_DROP (2 * STEP) /* no block ends more than this above a neighbour's underside (8 round) */

static float whole_below(float y) { return floorf(y / STEP + 1e-3f) * STEP; }

/* The bottoms: round 3's thickness carried from the front (+x, +z), with a cell's
 * own fringe no deeper than the map's usual thickness (typ); every block reaches
 * down to its neighbours' tops (else it would float apart from them) and is at
 * least a step thick; and no block hangs more than R5_DROP below any of its eight
 * neighbours (no stilts). Whole steps. */
/* No stilts: no block ends more than drop above any of its eight neighbours'
 * undersides; a deep block (a cliff's) takes the ones round it down with it,
 * tapering. */
static void r5_taper(ctx *c, const float *top, float drop)
{
    grid *g = &c->tops;
    int w = g->w, d = g->d;
    for (int it = 0, changed = 1; changed && it < 4096; it++) {
        changed = 0;
        for (int cz = 0; cz < d; cz++)
            for (int cx = 0; cx < w; cx++) {
                size_t i = (size_t)cz * (size_t)w + (size_t)cx;
                if (top[i] != top[i])
                    continue;
                for (int dz = -1; dz <= 1; dz++)
                    for (int dx = -1; dx <= 1; dx++) {
                        int x = cx + dx, z = cz + dz;
                        if ((!dx && !dz) || x < 0 || z < 0 || x >= w || z >= d)
                            continue;
                        size_t j = (size_t)z * (size_t)w + (size_t)x;
                        if (c->bot[j] == c->bot[j] && c->bot[i] > c->bot[j] + drop + 1e-4f)
                            c->bot[i] = c->bot[j] + drop, changed = 1, c->r5_raised++;
                    }
            }
    }
}

/* ---- round 8: the user's rule (2026-12-07) ----
 * T34_R8 bits: 1 a flat base per island; 2 front faces fill exactly what the game's side
 * leaves open; 4 what a front piece's tile left uncovered takes a whole tile; 8 no rock
 * points (cut-out texels) on the base's row: the bottom is one clean line. */
/* Ticket 59 (ADR 0006): on the floating staircase maps (c->stair) no flat base (1), and the bottom row
 * keeps its rock points (8) with nothing closed behind them (16): the cut-out shows the sky. */
static int r8_mode(const ctx *c) { return c->stair ? R8_MODE & ~(1 | 8 | 16) : R8_MODE; }

/* A flat base: every cell of an island (the cells joined side to side, seen from
 * above) ends at one depth, the island's deepest underside, so the bottom of
 * every outer wall is one straight line. Only ever deeper: no face the round 6
 * blocks had is shortened. */
static void r8_flat_base(ctx *c, const float *top)
{
    grid *g = &c->tops;
    int w = g->w, d = g->d;
    size_t n = (size_t)w * (size_t)d;
    int *comp = malloc(sizeof(int) * (n + 1)), *stack = malloc(sizeof(int) * (n + 1));
    if (!comp || !stack) {
        free(comp), free(stack);
        c->oom = 1;
        return;
    }
    for (size_t i = 0; i < n; i++)
        comp[i] = -1;
    for (size_t i0 = 0; i0 < n; i0++) {
        if (top[i0] != top[i0] || c->bot[i0] != c->bot[i0] || comp[i0] >= 0)
            continue;
        int sp = 0, nm = 0;
        float lo = c->bot[i0];
        stack[sp++] = (int)i0, comp[i0] = (int)i0;
        /* stack doubles as the member list: members are stack[0..nm) */
        while (nm < sp) {
            int i = stack[nm++], cx = i % w, cz = i / w;
            lo = fminf(lo, c->bot[i]);
            const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (int k = 0; k < 4; k++) {
                int x = cx + nb[k][0], z = cz + nb[k][1];
                if (x < 0 || z < 0 || x >= w || z >= d)
                    continue;
                int j = z * w + x;
                if (top[j] != top[j] || c->bot[j] != c->bot[j] || comp[j] >= 0)
                    continue;
                comp[j] = (int)i0, stack[sp++] = j;
            }
        }
        for (int k = 0; k < nm; k++)
            c->bot[stack[k]] = lo;
    }
    free(comp), free(stack);
}

/* Ticket 60: a foot line below the generator's underside deepens the column, down to the mesh's lowest
 * point at most. Everything under the old foot is then built as under any block that hangs deeper than
 * the game's side above it: the game's rock points left out turned where the block now stands behind
 * them (r5_hide), front faces and walls down to the new underside with the crumbling tile on their last
 * row (stair_fringe). A foot line above it is a cut, applied below as a base line is. */
static void r60_deepen(ctx *c, size_t j, float want)
{
    if (want == want && want < c->bot[j] - 1e-4f)
        c->bot[j] = fmaxf(want, c->ground);
}

/* ---- ticket 48: the user's cuts of the base ----
 * A cut (an HS_BASE edit, made in the editor) raises one cell's block so that it
 * ends at the step the cut names: the blocks under it are deleted. It only takes
 * away (a step below the generated underside changes nothing), and never makes a
 * block thinner than the least thickness every block keeps (mt under its top, to
 * a whole step: round 6's rule, the user's "each side at least one deep"). It runs
 * after the flat base, before anything reads c->bot, so every face the cut opens
 * is built by the same code as any other block's sides (build_axis' walls under a
 * higher underside, r5_fronts' front faces, round 7's backings), with its tiles:
 * the base stays closed. For one cell a later line wins. */
static void r48_cuts(ctx *c, const float *own, const float *top, float mt)
{
    const grid *g = &c->tops;
    size_t n = (size_t)g->w * (size_t)g->d;
    float *want = NULL;
    unsigned char *foot = NULL; /* ticket 60: per cell, 1 where its last line is a foot line (HS_FOOT) */
    for (int i = 0; i < c->nedits; i++) {
        const hs_edit *e = &c->edits[i];
        if (e->kind != HS_BASE && !(e->kind == HS_FOOT && c->stair))
            continue;
        int cx = e->s - (int)g->x0, cz = e->k - (int)g->z0;
        if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->d)
            continue;
        size_t j = (size_t)cz * (size_t)g->w + (size_t)cx;
        if (top[j] != top[j] || c->bot[j] != c->bot[j])
            continue; /* no block there: counted as missed */
        if (!want) {
            if (!(want = malloc(sizeof(float) * (n + 1)))) {
                c->oom = 1;
                return;
            }
            for (size_t k = 0; k < n; k++)
                want[k] = NAN;
        }
        if (e->kind == HS_FOOT && !foot && !(foot = calloc(n + 1, 1))) {
            free(want);
            c->oom = 1;
            return;
        }
        if (foot)
            foot[j] = e->kind == HS_FOOT;
        want[j] = (float)e->src_k * STEP;
        c->cut_used[i] = 1;
    }
    hs_base_cell *rec = NULL;
    if (c->flags & HS_RECORD_TILES) {
        int m = 0;
        for (size_t j = 0; j < n; j++)
            m += top[j] == top[j] && c->bot[j] == c->bot[j];
        if (m && !(rec = c->base = malloc(sizeof *rec * (size_t)m))) {
            free(want);
            c->oom = 1;
            return;
        }
    }
    for (size_t j = 0; j < n; j++) {
        if (top[j] != top[j] || c->bot[j] != c->bot[j])
            continue;
        /* the least thickness under the cell's lowest top: a cell can hold a lower top
           in part (a step, a slope), which a cut must stay under (bg021_05) */
        float lowest = top[j], y;
        for (int q = 0; q < 25; q++)
            if (top_at(c, g->x0 + (float)(j % (size_t)g->w) + 0.02f + 0.24f * (float)(q % 5),
                       g->z0 + (float)(j / (size_t)g->w) + 0.02f + 0.24f * (float)(q / 5), &y))
                lowest = fminf(lowest, y);
        float low = fmaxf(c->bot[j], whole_below(lowest - mt)), gen = c->bot[j];
        if (foot && foot[j])
            r60_deepen(c, j, want[j]);
        if (want && want[j] == want[j] && want[j] > c->bot[j] + 1e-4f && low > c->bot[j] + 1e-4f) {
            c->bot[j] = fminf(want[j], low);
            if (foot && foot[j] && c->stair_cut) /* ticket 60: its new last row takes the crumbling tile */
                c->stair_cut[j] = 1;
            if (!c->cut_cell && (!(c->cut_cell = calloc(n + 1, 1)) || !(c->cut_top = malloc(sizeof(float) * (n + 1))))) {
                free(want);
                c->oom = 1;
                return;
            }
            if (!c->cut_cell[n]) /* the tops, once */
                memcpy(c->cut_top, top, sizeof(float) * n), c->cut_cell[n] = 1;
            c->cut_cell[j] = 1;
        }
        if (rec) {
            hs_base_cell *r = &rec[c->base_cells++];
            r->x = (int)g->x0 + (int)(j % (size_t)g->w), r->z = (int)g->z0 + (int)(j / (size_t)g->w);
            r->top = top[j] / STEP, r->bot = gen / STEP, r->low = low / STEP, r->cut = c->bot[j] / STEP;
            r->own = isfinite(own[j]) ? own[j] / STEP : NAN;
            r->deep = c->stair ? c->ground / STEP : NAN;
        }
    }
    free(want), free(foot);
}

/* Ticket 59, the pillar rule: on a staircase map, a group of at most STAIR_PILLAR_CELLS cells side by
 * side hanging STAIR_PILLAR steps or more deeper than every cell round it (its eight neighbours outside
 * the group) ends at the deepest of those, though never higher than the map's depth N under its top
 * (stair_hang: a column cut to a step or two hung as a pane with nothing under it, bg111_09 18,3) nor
 * above a floor some view sees (cap, stair_floors). A long wall has cells as deep along it, so its
 * group is too large and the depth clamp (stair_clamp) handles it. Only the turned views change: the
 * game's own side below the new underside is left out there (r5_hide), 0 degrees is the game's. */
#define STAIR_PILLAR 3
#define STAIR_PILLAR_CELLS 3
static void stair_shave(ctx *c, const float *top, const float *cap)
{
    const grid *g = &c->tops;
    int w = g->w, d = g->d;
    size_t n = (size_t)w * (size_t)d;
    float *lv = malloc(sizeof(float) * (n + 1)), *to = malloc(sizeof(float) * (n + 1));
    int *seen = malloc(sizeof(int) * (n + 1)), *st = malloc(sizeof(int) * (n + 1));
    if (!lv || !to || !seen || !st) {
        free(lv), free(to), free(seen), free(st);
        c->oom = 1;
        return;
    }
    size_t nl = 0;
    for (size_t i = 0; i < n; i++) {
        to[i] = -INFINITY, seen[i] = 0;
        if (top[i] == top[i] && c->bot[i] == c->bot[i])
            lv[nl++] = c->bot[i];
    }
    for (size_t a = 1; a < nl; a++) /* the levels, deepest first */
        for (size_t b = a; b > 0 && lv[b] < lv[b - 1]; b--) {
            float t = lv[b];
            lv[b] = lv[b - 1], lv[b - 1] = t;
        }
    const int dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
    for (size_t l = 0; l < nl; l++) {
        if (l > 0 && lv[l] <= lv[l - 1] + 1e-4f)
            continue;
        float L = lv[l] + 1e-4f;
        int pass = (int)l + 1;
        for (size_t s0 = 0; s0 < n; s0++) {
            if (top[s0] != top[s0] || !(c->bot[s0] <= L) || seen[s0] == pass)
                continue;
            /* the group: the cells at or below L side by side with s0 */
            int comp[STAIR_PILLAR_CELLS], nc = 0, sp = 0;
            st[sp++] = (int)s0, seen[s0] = pass;
            while (sp) {
                int i = st[--sp];
                if (nc < STAIR_PILLAR_CELLS)
                    comp[nc] = i;
                nc++;
                int cx = i % w, cz = i / w;
                for (int k = 0; k < 4; k++) {
                    int x = cx + dx[k], z = cz + dz[k];
                    if (x < 0 || z < 0 || x >= w || z >= d)
                        continue;
                    int j = z * w + x;
                    if (top[j] == top[j] && c->bot[j] <= L && seen[j] != pass)
                        seen[j] = pass, st[sp++] = j;
                }
            }
            if (nc > STAIR_PILLAR_CELLS)
                continue;
            float rim = INFINITY, hi = -INFINITY;
            for (int a = 0; a < nc; a++) {
                int i = comp[a], cx = i % w, cz = i / w;
                hi = fmaxf(hi, c->bot[i]);
                for (int z = cz - 1; z <= cz + 1; z++)
                    for (int x = cx - 1; x <= cx + 1; x++) {
                        if (x < 0 || z < 0 || x >= w || z >= d)
                            continue;
                        int j = z * w + x, in = 0;
                        for (int b = 0; b < nc; b++)
                            in |= comp[b] == j;
                        if (!in && top[j] == top[j] && c->bot[j] == c->bot[j])
                            rim = fminf(rim, c->bot[j]);
                    }
            }
            if (isfinite(rim) && rim - hi >= STAIR_PILLAR * STEP - 1e-3f)
                for (int a = 0; a < nc; a++)
                    to[comp[a]] = fmaxf(to[comp[a]], rim);
        }
    }
    for (size_t i = 0; i < n; i++) {
        if (to[i] > -INFINITY)
            to[i] = fminf(fminf(to[i], whole_below(top[i] - c->stair_hang + 1e-3f)), cap[i]);
        if (to[i] > c->bot[i] + 1e-4f)
            c->bot[i] = fminf(to[i], top[i] - STEP), c->stair_cut[i] = 1;
    }
    free(lv), free(to), free(seen), free(st);
}

/* Ticket 59 (the user: "no original tiles are removed in anything"): per cell, the highest floor of the
 * game's (a triangle facing up) in its column more than the map's depth N under its top, that some view
 * sees: from just above it a ray towards one of the eight Quarter Angles' cameras gets out past the map's
 * mesh. The depth clamp and the pillar rule never end a column above such a floor (else r5_hide leaves it
 * out as floating under the block). A floor shut inside the model (bg111_08's tower) sees nothing and does
 * not count. cap: that floor, to the whole step at or below it; +inf where there is none. */
static void stair_floors(ctx *c, const float *top, float *cap)
{
    const grid *g = &c->tops;
    size_t n = (size_t)g->w * (size_t)g->d;
    for (size_t i = 0; i < n; i++)
        cap[i] = INFINITY;
    for (int t = 0; t < c->tris; t++) {
        if (N(c, t)[1] <= 0.3f)
            continue;
        float cx = 0, cz = 0, lo = 1e30f;
        for (int k = 0; k < 3; k++)
            cx += P(c, t, k)[0] / 3, cz += P(c, t, k)[2] / 3, lo = fminf(lo, P(c, t, k)[1]);
        int cell = cell_at(c, cx, cz);
        if (cell < 0 || top[cell] != top[cell] || lo >= top[cell] - c->stair_hang - 1e-3f || (isfinite(cap[cell]) && lo <= cap[cell]))
            continue;
        int seen = 0;
        for (int q = 0; q < 4 && !seen; q++) {
            float p[3] = {0, 0, 0};
            for (int j = 0; j < 3; j++) {
                float w = q == 3 ? 1.0f / 3 : j == q ? 0.8f : 0.1f;
                for (int a = 0; a < 3; a++)
                    p[a] += w * P(c, t, j)[a];
            }
            p[1] += 2e-3f;
            for (int y = 0; y < 8 && !seen; y++) {
                float ph = (float)(45 * y + 45) * 3.14159265f / 180, d[3] = {0.8660254f * cosf(ph), 0.5f, 0.8660254f * sinf(ph)};
                seen = !ray_hits(c, p, d, t);
            }
        }
        if (seen)
            cap[cell] = isfinite(cap[cell]) ? fmaxf(cap[cell], whole_below(lo + 1e-3f)) : whole_below(lo + 1e-3f);
    }
}

/* Ticket 59, the depth clamp (the user's marks: the game's deep walls cut too, long ones included): on a
 * staircase map, where a column hangs STAIR_CLAMP steps or more past the map's depth N (stair_hang), its
 * underside comes up to N under its top, as the new walls round it, though never above a cliff it holds
 * (att: down to the lower top in front) nor above a floor some view sees (cap). Group size and
 * neighbours do not matter. Only the turned views change: the game's side below is left out there
 * (r5_hide), and its last row above the new underside goes to a front face with the fringe tile
 * (stair_full_foot). 0 degrees is the game's. */
#define STAIR_CLAMP 5
static void stair_clamp(ctx *c, const float *top, const float *att, const float *cap)
{
    size_t n = (size_t)c->tops.w * (size_t)c->tops.d;
    for (size_t i = 0; i < n; i++) {
        if (top[i] != top[i] || c->bot[i] != c->bot[i] || top[i] - c->bot[i] < c->stair_hang + (float)STAIR_CLAMP * STEP - 1e-3f)
            continue;
        float nb = fmaxf(c->ground, fminf(fminf(whole_below(top[i] - c->stair_hang + 1e-3f), att[i]), cap[i]));
        if (nb > c->bot[i] + 1e-4f)
            c->bot[i] = nb, c->stair_cut[i] = 1;
    }
}

static void r5_bottoms(ctx *c, const float *own, const float *top, float typ)
{
    grid *g = &c->tops;
    int w = g->w, d = g->d;
    size_t n = (size_t)w * (size_t)d;
    float *th = malloc(sizeof(float) * (n + 1)), *att = malloc(sizeof(float) * (n + 1));
    /* round 6's least thickness (the user's check: every side at least one
     * deep): one cell, or the map's usual thickness where that is less (a thin
     * deck). T34_MINTHICK=STEPS overrides it, for trials. */
    float mt = fminf(typ, 1.0f);
    if (!th || !att) {
        free(th), free(att);
        c->oom = 1;
        return;
    }
    /* Ticket 59 (ADR 0006): a floating staircase. Every cell hangs the map's
     * usual depth under its own top (stair_hang), so the bottom climbs and falls
     * with the tops and there is sky under the high parts; a cell where the game
     * draws a side of its own hanging on nothing ends where that side ends, as
     * the Default View shows it. At least mt deep. No carrying back from the
     * cells in front, no taper, no smoothing, no flat base (r8_mode). */
    for (int cz = d - 1; c->stair && cz >= 0; cz--)
        for (int cx = w - 1; cx >= 0; cx--) {
            size_t i = (size_t)cz * (size_t)w + (size_t)cx;
            th[i] = NAN;
            if (top[i] != top[i]) {
                c->bot[i] = NAN;
                continue;
            }
            /* a cell with the game's own side ends where that side ends (at least a step under its top:
               round 6's least thickness, a cell, pushed bg111_06 12,3's two-step side a row lower, where
               nothing closed it) */
            c->bot[i] = isfinite(own[i]) ? fminf(own[i], top[i] - STEP) : fminf(top[i] - c->stair_hang, top[i] - mt);
        }
    for (int cz = d - 1; !c->stair && cz >= 0; cz--)
        for (int cx = w - 1; cx >= 0; cx--) {
            size_t i = (size_t)cz * (size_t)w + (size_t)cx;
            if (top[i] != top[i]) {
                c->bot[i] = NAN, th[i] = NAN;
                continue;
            }
            float b = -1e30f;
            int fronts = 0;
            for (int dir = 0; dir < 2; dir++) {
                int x = dir ? cx : cx + 1, z = dir ? cz + 1 : cz;
                if (x >= w || z >= d)
                    continue;
                size_t j = (size_t)z * (size_t)w + (size_t)x;
                if (c->bot[j] != c->bot[j])
                    continue;
                fronts++;
                b = fmaxf(b, fmaxf(c->bot[j], fminf(top[i], top[j]) - th[j]));
            }
            if (!fronts)
                b = top[i] - typ;
            if (isfinite(own[i])) {
                float oc = fmaxf(own[i], top[i] - typ);
                if (oc < b)
                    b = oc;
            }
            /* Round 6: every block at least mt thick (a stair's steps carried
             * each other's thin feet back: tops one step thick, which the user
             * saw as no thickness when turned). Unseen at 0 degrees. */
            if ((T34_MODE & 524288) && b > top[i] - mt)
                b = top[i] - mt;
            c->bot[i] = b;
            th[i] = fminf(top[i] - b, typ);
        }
    /* Attached: where the game's side on a cell's +x or +z edge goes down to the
     * top of the lower cell in front (a cliff between two levels), the block
     * reaches down to that top, else the cliff would be cut off when turned.
     * Ticket 75: on a staircase map, the cliffs on a cell's -x and -z edges too,
     * which only new walls close: a block ending above the lower top there left
     * a slot of sky between that top and its foot (bg111_09 9,14 at 270). */
    for (int cz = 0; cz < d; cz++)
        for (int cx = 0; cx < w; cx++) {
            size_t i = (size_t)cz * (size_t)w + (size_t)cx;
            if (top[i] != top[i])
                continue;
            float a = top[i] - STEP;
            for (int dir = 0; dir < (c->stair ? 4 : 2); dir++) {
                int x = dir == 0 ? cx + 1 : dir == 2 ? cx - 1 : cx, z = dir == 1 ? cz + 1 : dir == 3 ? cz - 1 : cz;
                int axis = dir & 1 ? 2 : 0;
                if (x < 0 || z < 0 || x >= w || z >= d)
                    continue;
                size_t j = (size_t)z * (size_t)w + (size_t)x;
                if (top[j] != top[j] || top[j] > top[i] - MIN_DROP)
                    continue;
                if (dir >= 2) { /* a new wall's cliff: the game draws no side there */
                    a = fminf(a, top[j]);
                    continue;
                }
                float edge = axis ? g->z0 + (float)cz + 1 : g->x0 + (float)cx + 1;
                float s0 = axis ? g->x0 + (float)cx : g->z0 + (float)cz;
                if (stock_floor(c, axis, edge, s0, top[i]) <= top[j] + MIN_DROP)
                    a = fminf(a, top[j]);
            }
            att[i] = fmaxf(c->ground, whole_below(a));
            c->bot[i] = fmaxf(c->ground, fminf(whole_below(c->bot[i]), att[i]));
        }
    /* No stilts: no block ends more than R5_DROP above any of its eight
     * neighbours' undersides; a deep block (a cliff's) takes the ones round it
     * down with it, tapering. */
    float drop = R5_DROP;
    if (!c->stair)
        r5_taper(c, top, drop);
    /* Ticket 59: on a staircase map no taper; the columns hanging far past the map's depth come up
     * (stair_clamp), then the pillars (stair_shave), never above a floor some view sees (stair_floors) */
    if (c->stair) {
        float *cap = malloc(sizeof(float) * (n + 1));
        if (!c->stair_cut)
            c->stair_cut = calloc(n + 1, 1);
        if (cap && c->stair_cut) {
            stair_floors(c, top, cap);
            stair_clamp(c, top, att, cap);
            for (size_t i = 0; i < n; i++) /* ticket 75: the pillar rule never ends a column above a cliff it holds either */
                cap[i] = fminf(cap[i], att[i]);
            stair_shave(c, top, cap);
        } else
            c->oom = 1;
        free(cap);
    }
    /* Round 6: a smooth underside. A cell deeper than both its neighbours
     * along x or along z (a flap, one cell wide) comes up to the shallower of
     * them, unless it holds a cliff (attached); one shallower than both (a
     * notch) goes down to the deeper. Then the taper again. */
    if ((T34_MODE & 2097152) && !c->stair)
        for (int round = 0, changed = 1; changed && round < 16; round++) {
            changed = 0;
            for (int cz = 0; cz < d; cz++)
                for (int cx = 0; cx < w; cx++) {
                    size_t i = (size_t)cz * (size_t)w + (size_t)cx;
                    if (top[i] != top[i])
                        continue;
                    for (int ax = 0; ax < 2; ax++) {
                        int xa = cx - !ax, za = cz - ax, xb = cx + !ax, zb = cz + ax;
                        if (xa < 0 || za < 0 || xb >= w || zb >= d)
                            continue;
                        size_t ja = (size_t)za * (size_t)w + (size_t)xa, jb = (size_t)zb * (size_t)w + (size_t)xb;
                        float ba = c->bot[ja], bb2 = c->bot[jb], bi = c->bot[i];
                        if (ba != ba || bb2 != bb2)
                            continue;
                        float lo = fminf(ba, bb2), hi = fmaxf(ba, bb2);
                        float cap = fminf(att[i], (T34_MODE & 524288) ? whole_below(top[i] - mt) : top[i] - STEP);
                        if (bi < lo - 1e-4f && fminf(lo, cap) > bi + 1e-4f)
                            c->bot[i] = fminf(lo, cap), changed = 1, c->r6_smoothed++;
                        else if (bi > hi + 1e-4f)
                            c->bot[i] = hi, changed = 1, c->r6_smoothed++;
                    }
                }
            r5_taper(c, top, drop);
        }
    if (r8_mode(c) & 1)
        r8_flat_base(c, top);
    if (c->nedits || (c->flags & HS_RECORD_TILES))
        r48_cuts(c, own, top, mt);
    free(th), free(att);
}

/* Which of the game's side triangles a turned view leaves out: on a floating
 * map, those below their cell's block (the fringe's deep strips, the narrow
 * legs, waterfalls past the island's underside); the cut-out rows (rock points
 * with sky between them, now in front of the block); and, where the game's side
 * goes on below the block, its row just above the block's underside, so that a
 * front face with the rock points takes its place. */
static int r5_column_below(const ctx *c, int axis, float plane, float s, float y)
{
    const strip *st = &c->side[axis ? 1 : 0][0];
    int sa = axis == 0 ? 2 : 0, k = (int)floorf(s - st->s0);
    if (k < 0 || k >= st->n)
        return 0;
    for (int i = st->start[k]; i < st->start[k + 1]; i++) {
        int u = st->idx[i];
        if (fabsf(P(c, u, 0)[axis] - plane) > EPS_PLANE)
            continue;
        float lo = 1e30f, cs = 0;
        for (int j = 0; j < 3; j++)
            lo = fminf(lo, P(c, u, j)[1]), cs += P(c, u, j)[sa] / 3;
        if (floorf(cs) == floorf(s) && lo < y - 1e-3f)
            return 1;
    }
    return 0;
}

/* Ticket 59: on a staircase map, the lowest point of the game's side on each
 * cell's +x and +z edge (c->sfoot). */
static int stair_feet(ctx *c)
{
    const grid *g = &c->tops;
    size_t n = (size_t)g->w * (size_t)g->d;
    if (!(c->sfoot = malloc(sizeof(float) * 2 * (n + 1))))
        return -1;
    for (size_t i = 0; i < 2 * n; i++)
        c->sfoot[i] = INFINITY;
    for (int t = 0; t < c->tris; t++) {
        const float *nr = N(c, t);
        int axis = nr[0] >= SIDE_MIN ? 0 : nr[2] >= SIDE_MIN ? 2 : -1;
        if (axis < 0)
            continue;
        int sa = axis == 0 ? 2 : 0;
        float pa = P(c, t, 0)[axis], s = 0, lo = 1e30f;
        for (int j = 0; j < 3; j++)
            s += P(c, t, j)[sa] / 3, lo = fminf(lo, P(c, t, j)[1]);
        int cell = cell_at(c, axis == 0 ? pa - 0.05f : s, axis == 0 ? s : pa - 0.05f);
        if (cell >= 0)
            c->sfoot[2 * (size_t)cell + (axis == 2)] = fminf(c->sfoot[2 * (size_t)cell + (axis == 2)], lo);
    }
    return 0;
}

/* Ticket 59: does a turned view keep the game's side triangle t (lowest point
 * lo) of cell `cell` as the Default View shows it? On a staircase map, where
 * the game's side on that edge of the cell ends at the block's underside: its
 * whole fringe stays, rock points, saw-tooth foot and all, and nothing is
 * closed behind them (r8_mode), so the sky shows between the points. */
static int stair_keeps(const ctx *c, int t, int cell, float lo)
{
    if (!c->stair || !c->sfoot || cell < 0)
        return 0;
    const float *nr = N(c, t);
    int axis = nr[0] >= SIDE_MIN ? 0 : nr[2] >= SIDE_MIN ? 2 : -1;
    float b = c->bot[cell], f = axis < 0 ? NAN : c->sfoot[2 * (size_t)cell + (axis == 2)];
    return b == b && isfinite(f) && fabsf(f - b) < STEP / 4 && lo >= b - 1e-3f;
}

/* Ticket 59: on a staircase map, where the game's own side on an edge of cell i reaches the block's
 * underside (its rock-point foot kept, stair_keeps) but its bottom row is not whole (half tiles, cut on
 * the diagonal: the saw-toothed foot), that row goes to a front face, which lays the fringe tile there
 * (stair_fringe), and the game's triangles in it are left out turned. A half row left alone opened the
 * block behind it (bg111_07 9,13), and a front face under the teeth hung as a wedge (bg111_10 3,13).
 * Returns 1 when it does (edge: the side's plane, s0: where the cell starts along it). */
static float stock_floor_at(const ctx *c, int axis, float edge, float s, float hi);
static int stair_full_foot(ctx *c, size_t i, int axis, float edge, float s0)
{
    if (!c->stair || !c->sfoot)
        return 0;
    float sf = c->sfoot[2 * i + (axis == 2)], b = c->bot[i], row = b + STEP;
    /* the game's side reaching the underside, or cut short by the clamp or the pillar rule (its own
       foot left out lower down: the fringe tile goes on its new last row) */
    if (!(b == b && ((isfinite(sf) && fabsf(sf - b) < STEP / 4) || (c->stair_cut && c->stair_cut[i] && isfinite(sf) && sf < b - 1e-3f))))
        return 0;
    int open = 0;
    for (int k = 0; k < NOUT && !open; k++)
        open = stock_floor_at(c, axis, edge, out_s(s0, k), row) > b + 2e-3f;
    if (!open)
        return 0;
    const strip *st = &c->side[axis ? 1 : 0][0];
    int sa = axis == 0 ? 2 : 0, ks = (int)floorf(s0 + 0.5f - st->s0);
    if (ks >= 0 && ks < st->n)
        for (int q = st->start[ks]; q < st->start[ks + 1]; q++) {
            int t = st->idx[q], in = 1;
            if (c->hid[t] || fabsf(P(c, t, 0)[axis] - edge) > EPS_PLANE)
                continue;
            for (int v = 0; v < 3 && in; v++)
                in = P(c, t, v)[1] <= row + 2e-3f && P(c, t, v)[1] >= b - 2e-3f && P(c, t, v)[sa] >= s0 - 2e-3f &&
                     P(c, t, v)[sa] <= s0 + 1 + 2e-3f;
            if (in)
                c->hid[t] = 1, c->r5_hidden++;
        }
    return 1;
}

static int holey_tile(const ctx *c, int axis, int t);
static int tile_partner(const ctx *c, int axis, int t);
static int r5_hide(ctx *c)
{
    c->hid = calloc((size_t)c->tris + 1, 1);
    if (!c->hid || (c->stair && stair_feet(c) < 0))
        return -1;
    for (int t = 0; t < c->tris; t++) {
        const float *nr = N(c, t);
        if (fabsf(nr[1]) > 0.3f) {
            /* Round 6: a top or a ceiling of a lower level, under the block's
             * underside (a passage floor under an arch whose sides were hidden):
             * it would float alone under the block. */
            if (!(T34_MODE & 262144))
                continue;
            float cx = 0, cz = 0, hi = -1e30f;
            for (int i = 0; i < 3; i++)
                cx += P(c, t, i)[0] / 3, cz += P(c, t, i)[2] / 3, hi = fmaxf(hi, P(c, t, i)[1]);
            int cell = cell_at(c, cx, cz);
            if (cell >= 0 && c->bot[cell] == c->bot[cell] && hi < c->bot[cell] - 1e-3f)
                c->hid[t] = 1, c->r5_hidden++, c->r6_tops++;
            continue;
        }
        float hl = sqrtf(nr[0] * nr[0] + nr[2] * nr[2]);
        if (hl < 0.5f)
            continue;
        float nx = nr[0] / hl, nz = nr[2] / hl, cx = 0, cz = 0, lo = 1e30f, hi = -1e30f;
        for (int i = 0; i < 3; i++)
            cx += P(c, t, i)[0] / 3, cz += P(c, t, i)[2] / 3, lo = fminf(lo, P(c, t, i)[1]), hi = fmaxf(hi, P(c, t, i)[1]);
        int cell = cell_at(c, cx - 0.05f * nx, cz - 0.05f * nz);
        if (cell < 0)
            continue;
        float b = c->bot[cell];
        if (b != b) { /* no top over it: hanging below the island round it? */
            const grid *g = &c->tops;
            int gx = cell % g->w, gz = cell / g->w;
            for (int dz = -1; dz <= 1; dz++)
                for (int dx = -1; dx <= 1; dx++) {
                    int x = gx + dx, z = gz + dz;
                    if (x < 0 || z < 0 || x >= g->w || z >= g->d)
                        continue;
                    float bj = c->bot[z * g->w + x];
                    if (bj == bj && (b != b || bj < b))
                        b = bj;
                }
            if (b != b)
                continue;
            if (hi <= b + 1e-3f)
                c->hid[t] = 1, c->r5_hidden++;
            continue;
        }
        int axis = nr[0] >= SIDE_MIN ? 0 : nr[2] >= SIDE_MIN ? 2 : -1, h = hi <= b + 1e-3f;
        if (!h && stair_keeps(c, t, cell, lo))
            continue;
        if (!h && axis >= 0) {
            float s = axis == 0 ? cz : cx;
            h = c->tile[t].cut ||
                (lo >= b - 1e-3f && hi <= b + STEP + 1e-3f && r5_column_below(c, axis, P(c, t, 0)[axis], s, b));
            /* Round 6: a tile with see-through texels on the block's side, under
             * the cell's top (rock points hanging over a lower cell, part-way
             * down a cliff): sky showed through it into the block. A front face
             * with a solid tile takes its place. */
            float ty;
            int pu = (T34_MODE & 1048576) ? tile_partner(c, axis, t) : -1;
            if (!h && pu >= 0 && c->tile[pu].cut) /* the whole tile, not half of it (a saw-tooth) */
                h = 1, c->r6_holey++;
            if (!h && (T34_MODE & 1048576) && (c->tile[t].fringe || (pu >= 0 && c->tile[pu].fringe)) && holey_tile(c, axis, t) && lo >= b - 1e-3f &&
                top_at(c, cx - 0.05f * nx, cz - 0.05f * nz, &ty) && hi <= ty + 1e-3f)
                h = 1, c->r6_holey++;
            /* Round 6: a see-through tile at the block's foot (the game's lattice
             * fringe hanging under a column): the front face closes it instead. */
            if (!h && (T34_MODE & 4194304) && lo <= b + STEP / 4 && hi <= b + 2 * STEP + 1e-3f &&
                (holey_tile(c, axis, t) || (pu >= 0 && holey_tile(c, axis, pu))))
                h = 1, c->r6_holey++, c->r6_feet++;
        }
        if (h)
            c->hid[t] = 1, c->r5_hidden++;
    }
    /* Round 6: below a row hidden part-way down a column (cut-out rock points
     * over a lower cell), the rest of that column of the game's side goes
     * too, down to the block's underside: the side left is then whole from the
     * top down, and the front face fills the rest without a gap between. */
    if (T34_MODE & 1048576)
        for (int t = 0; t < c->tris; t++) {
            const float *nr = N(c, t);
            int axis = nr[0] >= SIDE_MIN ? 0 : nr[2] >= SIDE_MIN ? 2 : -1;
            if (axis < 0 || !c->hid[t] || c->hid[t] == 2)
                continue;
            int sa = axis == 0 ? 2 : 0;
            float cs = 0, lo = 1e30f, hi = -1e30f, plane = P(c, t, 0)[axis];
            for (int i = 0; i < 3; i++)
                cs += P(c, t, i)[sa] / 3, lo = fminf(lo, P(c, t, i)[1]), hi = fmaxf(hi, P(c, t, i)[1]);
            int cell = cell_at(c, axis ? cs : plane - 0.05f, axis ? plane - 0.05f : cs);
            if (cell < 0 || c->bot[cell] != c->bot[cell] || lo < c->bot[cell] + 1e-3f)
                continue; /* hidden as below the underside: nothing under it to take */
            const strip *st = &c->side[axis ? 1 : 0][0];
            int k = (int)floorf(cs - st->s0);
            if (k < 0 || k >= st->n)
                continue;
            for (int q = st->start[k]; q < st->start[k + 1]; q++) {
                int u = st->idx[q];
                if (c->hid[u] || fabsf(P(c, u, 0)[axis] - plane) > EPS_PLANE)
                    continue;
                float ulo = 1e30f, uhi = -1e30f, us = 0;
                for (int i = 0; i < 3; i++)
                    ulo = fminf(ulo, P(c, u, i)[1]);
                if (stair_keeps(c, u, cell, ulo))
                    continue;
                ulo = 1e30f;
                for (int i = 0; i < 3; i++)
                    ulo = fminf(ulo, P(c, u, i)[1]), uhi = fmaxf(uhi, P(c, u, i)[1]), us += P(c, u, i)[sa] / 3;
                if (floorf(us) == floorf(cs) && uhi <= lo + 1e-3f && ulo >= c->bot[cell] - 1e-3f)
                    c->hid[u] = 2, c->r5_hidden++, c->r6_holey++;
            }
        }
    return 0;
}

/* Front faces: each block's +x and +z sides, from its underside up to the
 * game's side that is left (or up to the block in front's underside, or its own
 * top), wherever that side doesn't reach down. No hidden test: they are drawn
 * on turned views only. */
/* Round 5: how far down the game's side (hidden triangles left out) closes
 * the cell's +a side without a break, from its top. */
#define R5_CONTIG 0 /* tried: worse on every map but bg111_11 */
static float stock_foot_contig(const ctx *c, int axis, float edge, float s, float from)
{
    float h = STEP / 16, y = from - h / 2;
    /* tops stand a little above their sides' top edges: start within a quarter step */
    while (!stock_covers(c, axis, edge, s, y))
        if ((y -= h) < from - STEP / 4)
            return from;
    while (y - h > c->ground - STEP && stock_covers(c, axis, edge, s, y - h))
        y -= h;
    float lo = y - h, hi = y;
    for (int i = 0; i < 12; i++) {
        float mid = (lo + hi) / 2;
        if (stock_covers(c, axis, edge, s, mid))
            hi = mid;
        else
            lo = mid;
    }
    return hi;
}

static void r5_fronts(ctx *c, const float *top)
{
    grid *g = &c->tops;
    size_t ncell = (size_t)g->w * (size_t)g->d;
    for (int dir = 0; dir < 2; dir++) {
        c->ufoot[dir] = malloc(sizeof(float) * NOUT * (ncell + 1));
        c->ulo[dir] = malloc(sizeof(float) * (ncell + 1));
        if (!c->ufoot[dir] || !c->ulo[dir]) {
            c->oom = 1;
            return;
        }
        for (size_t i = 0; i < ncell; i++)
            c->ulo[dir][i] = NAN;
    }
    /* The upper band: where the cell stands above its lower neighbour, the
     * game's side between the neighbour's top and the cell's top, if the hiding
     * took rows of it away (its cut-out rock points). */
    for (int cz = 0; cz < g->d; cz++)
        for (int cx = 0; cx < g->w; cx++) {
            size_t i = (size_t)cz * (size_t)g->w + (size_t)cx;
            if (top[i] != top[i] || c->bot[i] != c->bot[i])
                continue;
            for (int dir = 0; dir < 2; dir++) {
                int x = dir ? cx : cx + 1, z = dir ? cz + 1 : cz, axis = dir ? 2 : 0;
                size_t j = (size_t)z * (size_t)g->w + (size_t)x;
                if (!(x < g->w && z < g->d && top[j] == top[j] && c->bot[j] == c->bot[j]))
                    continue;
                float lo = fmaxf(top[j], c->bot[i]);
                if (lo >= top[i] - MIN_DROP)
                    continue;
                float edge = axis ? g->z0 + (float)cz + 1 : g->x0 + (float)cx + 1;
                float s0 = axis ? g->x0 + (float)cx : g->z0 + (float)cz, hi = -1e30f;
                float *fo = &c->ufoot[dir][NOUT * i];
                for (int k = 0; k < NOUT; k++) {
                    /* only where the hiding took some of the game's side away */
                    float kept = stock_foot_contig(c, axis, edge, out_s(s0, k), top[i]);
                    unsigned char *hid = c->hid;
                    c->hid = NULL;
                    float full = stock_foot_contig(c, axis, edge, out_s(s0, k), top[i]);
                    c->hid = hid;
                    hi = fmaxf(hi, fo[k] = full < kept - STEP / 8 ? kept : lo);
                }
                if (hi > lo + MIN_DROP)
                    c->ulo[dir][i] = lo;
            }
        }
    for (int cz = 0; cz < g->d; cz++)
        for (int cx = 0; cx < g->w; cx++) {
            size_t i = (size_t)cz * (size_t)g->w + (size_t)cx;
            if (top[i] != top[i])
                continue;
            for (int dir = 0; dir < 2; dir++) {
                int x = dir ? cx : cx + 1, z = dir ? cz + 1 : cz, axis = dir ? 2 : 0;
                size_t j = (size_t)z * (size_t)g->w + (size_t)x;
                int has = x < g->w && z < g->d && c->bot[j] == c->bot[j];
                float upto = has ? fminf(c->bot[j], top[i]) : top[i];
                float edge = axis ? g->z0 + (float)cz + 1 : g->x0 + (float)cx + 1;
                float s0 = axis ? g->x0 + (float)cx : g->z0 + (float)cz;
                float *fo = &c->ffoot[dir][NOUT * i];
                int whole_foot = stair_full_foot(c, i, axis, edge, s0);
                if (whole_foot && c->bot[i] >= upto - MIN_DROP) {
                    for (int k = 0; k < NOUT; k++)
                        fo[k] = c->bot[i] + STEP;
                    continue;
                }
                if (c->bot[i] >= upto - MIN_DROP)
                    continue;
                /* Ticket 59: on a staircase map the block in front can end above this one's foot (a tall wall
                   of the game's behind a shallower block): the band between can be open at its top, under that
                   block, so it is filled the same way */
                if (has && ((c->cut_cell && c->cut_cell[j]) || c->stair)) {
                    /* Ticket 48: the block in front was cut. The game's side here may
                     * have windows the block in front closed (stock_floor_at looks
                     * through them, down to the side's lowest foot): the front face
                     * fills the whole band up to that block's new underside, less
                     * the game's own triangles kept on the plane (r8_front_exact). */
                    for (int k = 0; k < NOUT; k++)
                        fo[k] = whole_foot ? fmaxf(upto, c->bot[i] + STEP) : upto;
                    continue;
                }
                if (!R5_CONTIG) {
                    for (int k = 0; k < NOUT; k++)
                        fo[k] = stock_floor_at(c, axis, edge, out_s(s0, k), upto);
                    for (int k = 0; k < NOUT && whole_foot; k++)
                        fo[k] = fmaxf(fo[k], c->bot[i] + STEP);
                    continue;
                }
                /* The game's side left closes the block from upto down without a
                 * break to the outline; the bits of it left lower (half tiles of
                 * a saw-toothed foot whose other halves were hidden) go too, the
                 * front face takes their place. */
                for (int k = 0; k < NOUT; k++)
                    fo[k] = stock_foot_contig(c, axis, edge, out_s(s0, k), upto);
                for (int k = 0; k < NOUT && whole_foot; k++)
                    fo[k] = fmaxf(fo[k], c->bot[i] + STEP);
                const strip *st = &c->side[axis ? 1 : 0][0];
                int sa = axis == 0 ? 2 : 0, ks = (int)floorf(s0 + 0.5f - st->s0);
                if (ks < 0 || ks >= st->n)
                    continue;
                for (int q = st->start[ks]; q < st->start[ks + 1]; q++) {
                    int t = st->idx[q], under = 1;
                    if (c->hid[t] || fabsf(P(c, t, 0)[axis] - edge) > EPS_PLANE)
                        continue;
                    for (int v = 0; v < 3 && under; v++) {
                        float u = (P(c, t, v)[sa] - s0) * (NOUT - 1);
                        int k0 = (int)floorf(u);
                        k0 = k0 < 0 ? 0 : k0 > NOUT - 2 ? NOUT - 2 : k0;
                        float w = fminf(1, fmaxf(0, u - (float)k0)), f = fo[k0] + w * (fo[k0 + 1] - fo[k0]);
                        under = P(c, t, v)[1] <= f + 2e-3f && P(c, t, v)[1] >= c->bot[i] - 2e-3f;
                    }
                    if (under)
                        c->hid[t] = 1, c->r5_hidden++;
                }
            }
        }
}

/* Ticket 50: does side triangle t end in rock points? More than half of its
 * texture is cut out (the atlas's cut-out mask). A floating island's columns
 * end in the game's rock points; a map on the ground ends in earth, whose foot
 * tile has at most a thin zig-zag cut out (under 8% on the ground maps but
 * bg120_05, a tower in the sky, see build_bottoms). */
static int rock_point(const ctx *c, int t)
{
    const hs_vertex *vv = &c->v[3 * t];
    int cut = 0, all = 0;
    for (int a = 0; a <= 16; a++)
        for (int b = 0; a + b <= 16; b++) {
            float wa = (0.02f + (float)a) / 16.06f, wb = (0.02f + (float)b) / 16.06f, wc = 1 - wa - wb;
            float tu = wa * vv[0].uv[0] + wb * vv[1].uv[0] + wc * vv[2].uv[0];
            float tv = wa * vv[0].uv[1] + wb * vv[1].uv[1] + wc * vv[2].uv[1];
            int ux = (int)floorf(tu * 2048), vy = (int)floorf(tv * 1024);
            ux = ux < 0 ? 0 : ux > 2047 ? 2047 : ux, vy = vy < 0 ? 0 : vy > 1023 ? 1023 : vy;
            cut += c->alpha[(size_t)vy * 2048 + (size_t)ux] < 128, all++;
        }
    return 2 * cut > all;
}

/* ---- ticket 59: the sky maps hang as a floating staircase (ADR 0006) ----
 * The twelve maps bg111_01 to bg111_12, by their mesh's key (vertex count and
 * hs_mesh_sum, as the edits files and cut-out masks name a mesh). A list, not a
 * test: the ADR decides these twelve by name, the user shapes each by hand
 * (tickets 60, 61), and bg111_13, the bg021 ruins and bg022_01, which float too,
 * keep round 8's flat base. A test that happens to split them today could move
 * a map across with any later change to the generator. */
static const struct { int count; uint32_t sum; } stair_maps[] = {
    {10338, 0xe9786c0fu}, {12888, 0x2b974445u}, {12480, 0x36191f52u}, {11661, 0xde2707bau}, /* bg111_01 to _04 */
    {13452, 0x59da41adu}, {7731, 0x5d1e5672u},  {6615, 0x7133a3c3u},  {11034, 0x10323f0bu}, /* bg111_05 to _08 */
    {10833, 0xbed921c8u}, {13902, 0xd1bea4beu}, {7437, 0x9152ef55u},  {13989, 0x86a9175bu}, /* bg111_09 to _12 */
};
static int stair_map(const hs_vertex *mesh, int count)
{
    uint32_t sum = 0;
    for (size_t i = 0; i < sizeof stair_maps / sizeof *stair_maps; i++)
        if (stair_maps[i].count == count && (sum || (sum = hs_mesh_sum(mesh, count))) && stair_maps[i].sum == sum)
            return 1;
    return 0;
}

/* How far a staircase map's columns hang under their tops: the median hang of
 * the game's own sides at the Default View (ticket 55's profile), to a whole
 * step. Each +x or +z side of a cell whose neighbour across it has no top (the
 * island's outline seen from above): its foot is the lowest point of the game's
 * faces on that side's plane over the cell; its hang is the cell's top less
 * that foot. 7 steps on bg111_02 and _07, 6 on bg111_10. */
static float stair_depth(ctx *c, const float *top)
{
    const grid *g = &c->tops;
    size_t n = (size_t)g->w * (size_t)g->d;
    float *foot = malloc(sizeof(float) * 2 * (n + 1)), *list = malloc(sizeof(float) * 2 * (n + 1));
    float hang = 6 * STEP;
    if (!foot || !list) {
        free(foot), free(list);
        c->oom = 1;
        return hang;
    }
    for (size_t i = 0; i < 2 * n; i++)
        foot[i] = INFINITY;
    for (int t = 0; t < c->tris; t++) {
        const float *nr = N(c, t);
        int axis = nr[0] >= SIDE_MIN ? 0 : nr[2] >= SIDE_MIN ? 2 : -1;
        if (axis < 0)
            continue;
        int sa = axis == 0 ? 2 : 0;
        float pa = P(c, t, 0)[axis], lo = 1e30f, s0 = 1e30f, s1 = -1e30f, flat = 0;
        for (int j = 0; j < 3; j++) {
            const float *q = P(c, t, j);
            lo = fminf(lo, q[1]), s0 = fminf(s0, q[sa]), s1 = fmaxf(s1, q[sa]), flat = fmaxf(flat, fabsf(q[axis] - pa));
        }
        if (flat > 0.01f || fabsf(pa - roundf(pa)) > 0.01f)
            continue;
        int a = (int)roundf(pa - (axis == 0 ? g->x0 : g->z0)) - 1; /* the cell behind the side */
        for (int k = (int)floorf(s0 + 1e-3f); (float)k < s1 - 1e-3f; k++) {
            int cs = k - (int)(axis == 0 ? g->z0 : g->x0), cx = axis == 0 ? a : cs, cz = axis == 0 ? cs : a;
            if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->d)
                continue;
            size_t i = (size_t)cz * (size_t)g->w + (size_t)cx;
            int nx = cx + (axis == 0), nz = cz + (axis == 2);
            if (top[i] != top[i] || (nx < g->w && nz < g->d && top[(size_t)nz * (size_t)g->w + (size_t)nx] == top[(size_t)nz * (size_t)g->w + (size_t)nx]))
                continue;
            float *f = &foot[2 * i + (axis == 2)];
            *f = fminf(*f, lo);
        }
    }
    int m = 0;
    for (size_t i = 0; i < 2 * n; i++)
        if (isfinite(foot[i]))
            list[m++] = (top[i / 2] - foot[i]) / STEP;
    if (m) {
        qsort(list, (size_t)m, sizeof *list, cmp_float);
        float k = (float)(m - 1) * 0.5f, med = list[(int)k];
        if ((int)k + 1 < m)
            med += (list[(int)k + 1] - med) * (k - floorf(k));
        hang = roundf(med) * STEP;
    }
    free(foot), free(list);
    return hang;
}

static int build_bottoms(ctx *c)
{
    grid *g = &c->tops;
    size_t n = (size_t)g->w * (size_t)g->d;
    c->bot = malloc(sizeof(float) * (n + 1));
    float *own = malloc(sizeof(float) * (n + 1)), *top = malloc(sizeof(float) * (n + 1));
    if (!c->bot || !own || !top) {
        free(own), free(top);
        return -1;
    }
    c->ffoot[0] = malloc(sizeof(float) * NOUT * (n + 1)), c->ffoot[1] = malloc(sizeof(float) * NOUT * (n + 1));
    c->fback[0] = malloc(sizeof(float) * (n + 1)), c->fback[1] = malloc(sizeof(float) * (n + 1));
    if (!c->ffoot[0] || !c->ffoot[1] || !c->fback[0] || !c->fback[1]) {
        free(own), free(top);
        return -1;
    }
    for (size_t i = 0; i < NOUT * n; i++)
        c->ffoot[0][i] = c->ffoot[1][i] = NAN;
    for (size_t i = 0; i < n; i++)
        c->fback[0][i] = c->fback[1][i] = NAN;
    for (size_t i = 0; i < n; i++) {
        float y;
        own[i] = INFINITY;
        top[i] = top_at(c, g->x0 + (float)(i % (size_t)g->w) + 0.5f, g->z0 + (float)(i / (size_t)g->w) + 0.5f, &y) ? y : NAN;
    }
    /* Does the map float? Most of its outer +x and +z edge (the side of its
     * earth, at each whole s) ends more than a step above the mesh's lowest
     * point. On a map that stands on the ground, the outer edge reaches the
     * ground nearly everywhere (pits and moats aside).
     * Ticket 50: or, with the atlas's cut-out mask, most of that edge ends in
     * rock points (rock_point). The bg021 sky ruins are islands whose outer
     * walls all end at one depth, the mesh's lowest point, so they fail the
     * first test; their walls end in rock points as the floating islands' do,
     * where a ground map's end in earth. A map that passes only this way and
     * has nothing hanging on nothing (floating below stays 0: a tower whose
     * walls all reach its foot) is built as today. */
    int cols = 0, hanging = 0, rocky = 0;
    for (int axis = 0; axis <= 2; axis += 2) {
        const strip *st = &c->side[axis ? 1 : 0][0];
        for (int k = 0; k < st->n; k++) {
            float outer = -1e30f, foot = 1e30f;
            for (int i = st->start[k]; i < st->start[k + 1]; i++)
                outer = fmaxf(outer, P(c, st->idx[i], 0)[axis]);
            for (int i = st->start[k]; i < st->start[k + 1]; i++) {
                int t = st->idx[i];
                if (fabsf(P(c, t, 0)[axis] - outer) <= EPS_PLANE)
                    for (int j = 0; j < 3; j++)
                        foot = fminf(foot, P(c, t, j)[1]);
            }
            if (foot > 1e29f)
                continue;
            cols++;
            /* Round 3: only a side at the map's own edge on that line counts:
             * the outermost top there ends within half a cell of it. A plain
             * with no side at its edge (bg112_01's black plane, a room sunk in
             * it) is not an island hanging in the sky. */
            float edge = -1e30f, y;
            for (int i = (axis ? g->d : g->w) - 1; i >= 0; i--) {
                float s = st->s0 + (float)k + 0.5f, a = (axis ? g->z0 : g->x0) + (float)i + 0.5f;
                if (top_at(c, axis ? s : a, axis ? a : s, &y)) {
                    edge = a + 0.5f;
                    break;
                }
            }
            if (outer < edge - 0.5f - EPS_PLANE)
                continue;
            hanging += foot > c->ground + STEP + MIN_DROP;
            int rock = 0;
            for (int i = st->start[k]; c->alpha && !rock && i < st->start[k + 1]; i++) {
                int t = st->idx[i];
                if (fabsf(P(c, t, 0)[axis] - outer) <= EPS_PLANE &&
                    fminf(P(c, t, 0)[1], fminf(P(c, t, 1)[1], P(c, t, 2)[1])) <= foot + 1e-3f)
                    rock = rock_point(c, t);
            }
            rocky += rock;
        }
    }
    c->t34_hang = cols ? (float)hanging / (float)cols : 0;
    int floating = 0;
    if (2 * hanging <= cols && 2 * rocky <= cols && !(T34_MODE & 8))
        goto settle;
    for (int t = 0; t < c->tris; t++) {
        const float *nr = N(c, t);
        if (fabsf(nr[1]) > 0.3f)
            continue;
        float hl = sqrtf(nr[0] * nr[0] + nr[2] * nr[2]);
        if (hl < 0.5f)
            continue;
        float nx = nr[0] / hl, nz = nr[2] / hl, cx = 0, cz = 0, lo = 1e30f, hi = -1e30f;
        for (int i = 0; i < 3; i++)
            cx += P(c, t, i)[0] / 3, cz += P(c, t, i)[2] / 3, lo = fminf(lo, P(c, t, i)[1]), hi = fmaxf(hi, P(c, t, i)[1]);
        float out;
        int open = !top_at(c, cx + 0.05f * nx, cz + 0.05f * nz, &out) || out < lo - MIN_DROP || (out > hi + MIN_DROP && !(T34_MODE & 32));
        int cell = cell_at(c, cx - 0.05f * nx, cz - 0.05f * nz);
        if (!open || cell < 0 || !(top[cell] > lo + MIN_DROP))
            continue;
        if ((T34_MODE & 64) && lo < c->ground + STEP + MIN_DROP)
            continue; /* reaches the mesh's lowest point: a waterfall or a pit's wall, not the underside */
        /* Only the foot of the face: no face of the same plane goes on below it. */
        float d = nx * P(c, t, 0)[0] + nz * P(c, t, 0)[2], q[2] = {nz * cx - nx * cz, lo - 0.05f};
        int below = 0;
        for (int u = 0; u < c->tris && !below; u++) {
            const float *m = N(c, u);
            if (u == t || fabsf(m[0] - nr[0]) > 1e-3f || fabsf(m[2] - nr[2]) > 1e-3f || fabsf(m[1] - nr[1]) > 0.3f)
                continue;
            if (fabsf(nx * P(c, u, 0)[0] + nz * P(c, u, 0)[2] - d) > EPS_PLANE)
                continue;
            float a[2], b[2], e[2], w[3];
            const float *pa = P(c, u, 0), *pb = P(c, u, 1), *pe = P(c, u, 2);
            a[0] = nz * pa[0] - nx * pa[2], a[1] = pa[1];
            b[0] = nz * pb[0] - nx * pb[2], b[1] = pb[1];
            e[0] = nz * pe[0] - nx * pe[2], e[1] = pe[1];
            below = bary(a, b, e, q, w) && inside(w);
        }
        if (below)
            continue;
        if ((T34_MODE & 4096) && !seen_at_foot(c, t))
            continue;
        if (lo < own[cell])
            own[cell] = lo;
    }
    for (size_t i = 0; i < n; i++)
        if (isfinite(own[i]) && own[i] > c->ground + MIN_DROP)
            floating++;
    c->t34_cells = floating;
settle:
    if (floating && (T34_MODE & 2048)) {
        /* Round 3: closed, slim bodies. A cell with stock sides hanging on
         * nothing reaches their lowest foot (each such side has its rock
         * behind it). Other cells are read from the cells in front of them
         * (+x, +z): the island's thickness carries back, but never deeper
         * than the map's usual fringe thickness (the median over the cells
         * with their own fringe), so a deep cliff or a waterfall in the
         * middle keeps its own body without dragging everything behind it
         * down; and never below a front cell's bottom (seen from the front
         * nothing may show under the cell in front). */
        float *th = malloc(sizeof(float) * (n + 1));
        float *list = malloc(sizeof(float) * (n + 1));
        if (!th || !list) {
            free(th), free(list), free(own), free(top);
            return -1;
        }
        int m = 0;
        for (size_t i = 0; i < n; i++)
            if (isfinite(own[i]) && top[i] == top[i])
                list[m++] = top[i] - own[i];
        qsort(list, (size_t)m, sizeof *list, cmp_float);
        float typ = m ? list[m / 2] : 4 * STEP;
        c->t34_typ = typ;
        if (c->stair)
            c->stair_hang = stair_depth(c, top);
        if (T34_MODE & 16384) { /* round 4: the hidden test needs the cut-out tiles */
            c->floats = 1;
            mark_cut(c);
            if ((c->offax = malloc(sizeof(int) * (size_t)(c->tris + 1))))
                for (int t = 0; t < c->tris; t++) {
                    const float *nr = N(c, t);
                    if (fabsf(nr[1]) <= 0.3f && (nr[0] >= 0.3f || nr[2] >= 0.3f) && nr[0] < SIDE_MIN && nr[2] < SIDE_MIN)
                        c->offax[c->noffax++] = t;
                }
        }
        if (T34_MODE & 65536) {
            r5_bottoms(c, own, top, typ);
            if (!c->oom && r5_hide(c) == 0)
                r5_fronts(c, top);
            free(th), free(list);
            goto settled;
        }
        for (int cz = g->d - 1; cz >= 0; cz--)
            for (int cx = g->w - 1; cx >= 0; cx--) {
                size_t i = (size_t)cz * (size_t)g->w + (size_t)cx;
                if (top[i] != top[i]) {
                    c->bot[i] = NAN, th[i] = NAN;
                    continue;
                }
                float b = -1e30f, front = -1e30f;
                int fronts = 0;
                for (int dir = 0; dir < 2; dir++) {
                    int x = dir ? cx : cx + 1, z = dir ? cz + 1 : cz;
                    if (x >= g->w || z >= g->d)
                        continue;
                    size_t j = (size_t)z * (size_t)g->w + (size_t)x;
                    if (c->bot[j] != c->bot[j])
                        continue;
                    fronts++;
                    front = fmaxf(front, c->bot[j]);
                    b = fmaxf(b, fmaxf(c->bot[j], fminf(top[i], top[j]) - th[j]));
                }
                if (!fronts)
                    b = top[i] - typ;
                if (isfinite(own[i]) && own[i] < b)
                    b = own[i];
                /* Closed: where the cell would hang below the cell in front of
                 * it (or below its own top, with nothing in front), the game's
                 * own side must close it, or that new wall would end in a free
                 * edge seen from the side. Else it ends where the stock side
                 * does. */
                for (int dir = 0; dir < 2 && (T34_MODE & 8192); dir++) {
                    int x = dir ? cx : cx + 1, z = dir ? cz + 1 : cz, axis = dir ? 2 : 0;
                    size_t j = (size_t)z * (size_t)g->w + (size_t)x;
                    int has = x < g->w && z < g->d && c->bot[j] == c->bot[j];
                    float upto = has ? fminf(c->bot[j], top[i]) : top[i];
                    if (b >= upto - MIN_DROP)
                        continue;
                    float edge = axis ? g->z0 + (float)cz + 1 : g->x0 + (float)cx + 1;
                    float s0 = axis ? g->x0 + (float)cx : g->z0 + (float)cz;
                    float f = stock_floor(c, axis, edge, s0, upto);
                    if (f > b + MIN_DROP && (T34_MODE & 16384)) {
                        /* Round 4: the block keeps its depth, and a front face
                         * closes it under the game's side, as far down as the
                         * stock camera can't see it (all the way with 32768). */
                        float *fo = &c->ffoot[dir][NOUT * i];
                        for (int k = 0; k < NOUT; k++)
                            fo[k] = stock_floor_at(c, axis, edge, out_s(s0, k), upto);
                        float need = (T34_MODE & 32768) ? b : hidden_floor(c, axis, edge, s0, fo, b);
                        /* The game's side above now ends mid-wall: its lowest rows are
                         * cut out between the rock points, and through them one saw
                         * into the block. A backing a hundredth inside closes them,
                         * where the stock camera can't see it through those holes. */
                        float fmin = 1e30f, fmax = -1e30f;
                        for (int k = 0; k < NOUT; k++)
                            fmin = fminf(fmin, fo[k]), fmax = fmaxf(fmax, fo[k]);
                        float bt = fminf(upto, fmax + CUT_ROWS * STEP);
                        if ((T34_MODE & 32768) || hidden_back(c, axis, edge, s0, fmin, bt))
                            c->fback[dir][i] = bt;
                        else
                            c->t34_back_open++;
                        if (need > b + MIN_DROP) {
                            /* raised: to a whole step, and no strip under half a step */
                            float ftop = -1e30f;
                            for (int k = 0; k < NOUT; k++)
                                ftop = fmaxf(ftop, fo[k]);
                            need = ceilf(need / STEP - 1e-3f) * STEP;
                            if (need > ftop - STEP / 2)
                                need = fmaxf(ftop, f);
                        }
                        if (need > b + MIN_DROP)
                            c->t34_raised_area += need - b, b = need, c->t34_raised++;
                    } else if (f > b + MIN_DROP)
                        b = f, c->t34_closed++;
                }
                if (b > top[i] - STEP + MIN_DROP) {
                    b = fmaxf(c->ground, floorf(top[i] / STEP + 0.5f) * STEP - STEP);
                    c->t34_capped++;
                }
                c->bot[i] = b;
                th[i] = fminf(top[i] - b, typ);
                (void)front;
            }
        free(th), free(list);
        goto settled;
    }
    /* Front to back: +x and +z first. */
    for (int cz = g->d - 1; cz >= 0; cz--)
        for (int cx = g->w - 1; cx >= 0; cx--) {
            size_t i = (size_t)cz * (size_t)g->w + (size_t)cx;
            if (top[i] != top[i]) {
                c->bot[i] = NAN;
                continue;
            }
            float b = c->ground;
            if (!floating) {
            } else if (isfinite(own[i]) && !(T34_MODE & 1)) {
                b = own[i];
            } else {
                float nb = -1e30f, nb2 = 1e30f, mine = isfinite(own[i]) ? own[i] : -1e30f;
                /* The next cell in front along +x and along +z, across a hole if
                 * there is one (a pit, a gap between islands). */
                for (int dir = 0; dir < 2; dir++)
                    for (int k = 1;; k++) {
                        int x = dir ? cx : cx + k, z = dir ? cz + k : cz;
                        if (x >= g->w || z >= g->d || (k > 1 && !(T34_MODE & 128)))
                            break;
                        size_t j = (size_t)z * (size_t)g->w + (size_t)x;
                        if (c->bot[j] == c->bot[j]) {
                            nb = fmaxf(nb, c->bot[j]), nb2 = fminf(nb2, c->bot[j]);
                            break;
                        }
                    }
                if (T34_MODE & 16)
                    nb = nb2 < 1e29f ? nb2 : -1e30f;
                b = nb > -1e29f ? nb : isfinite(own[i]) ? own[i] : c->ground;
                if (isfinite(own[i]) && mine < b)
                    b = mine;
            }
            if (T34_MODE & 512) /* analysis: today's bottoms, the mesh's lowest point */
                b = c->ground;
            else if (b > top[i] - STEP + MIN_DROP && floating) {
                b = fmaxf(c->ground, floorf(top[i] / STEP + 0.5f) * STEP - STEP);
                c->t34_capped++;
            }
            c->bot[i] = b;
        }
settled:
    c->floats = floating > 0;
    free(own), free(top);
    return 0;
}

/* The underside under the cell at (x, z): the ground where unknown. */
static float bottom_at(const ctx *c, float x, float z)
{
    int cell = cell_at(c, x, z);
    return cell >= 0 && c->bot[cell] == c->bot[cell] ? c->bot[cell] : c->ground;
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

/* Ticket 46, round 2: is top triangle t one the game draws see-through whole
 * (nine tenths of the points of a grid inside it at cut-out texels)? The town
 * maps paint a house's roof on flat tops and lay such an invisible top over the
 * cells the painting leaves open (bg000_50: a cell beside a house, over nothing).
 * It closes nothing: a turned view looks through it. */
static int is_lid(ctx *c, int t)
{
    if (c->lid[t] != 2)
        return c->lid[t];
    const hs_vertex *a = &c->v[3 * t];
    int n = 0, cut = 0;
    for (int p = 0; p <= 16; p++)
        for (int q = 0; p + q <= 16; q++) {
            float w0 = (0.5f + (float)p) / 17.5f, w1 = (0.5f + (float)q) / 17.5f, w2 = 1 - w0 - w1;
            int x = (int)floorf((w0 * a[0].uv[0] + w1 * a[1].uv[0] + w2 * a[2].uv[0]) * HS_ATLAS_W);
            int y = (int)floorf((w0 * a[0].uv[1] + w1 * a[1].uv[1] + w2 * a[2].uv[1]) * HS_ATLAS_H);
            x = x < 0 ? 0 : x >= HS_ATLAS_W ? HS_ATLAS_W - 1 : x, y = y < 0 ? 0 : y >= HS_ATLAS_H ? HS_ATLAS_H - 1 : y;
            n++, cut += c->alpha[(size_t)y * HS_ATLAS_W + (size_t)x] == 0;
        }
    return c->lid[t] = (signed char)(10 * cut >= 9 * n);
}

/* Ticket 46, round 2: the top a turned view sees at (x, z): the highest top
 * triangle over it that is not a lid (is_lid), and lower than below; -1 if none. */
static int top_seen(ctx *c, float x, float z, float below, float *y)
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
        if (h > best && h < below && !is_lid(c, t))
            best = h, found = t;
    }
    *y = best;
    return found;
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
    edges e = {NO_EDGE, NO_EDGE, 0, 0, 0, 0, 0, 0, 0};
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
static int find_partner(const ctx *c, int axis, int t);
static int tile_partner(const ctx *c, int axis, int t)
{
    int *memo = c->partner[axis ? 1 : 0];
    if (!memo)
        return find_partner(c, axis, t);
    if (memo[t] == -2)
        memo[t] = find_partner(c, axis, t);
    return memo[t];
}

static int find_partner(const ctx *c, int axis, int t)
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

static int side_at(const ctx *c, int axis, int sign, float s, float y, float beyond, float want_plane, float w[3]);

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
        c->tile[t].fringe = 0;
        if (other >= 0) { /* ticket 34: a floating fringe's lowest tile */
            float box[4], w[3], out;
            tile_box(c, axis, t, box);
            float pa = P(c, t, 0)[axis], ox = axis == 0 ? pa + EPS_PLANE : s, oz = axis == 0 ? s : pa + EPS_PLANE;
            int below = side_at(c, axis, +1, s, box[2] - STEP / 2, 0, pa, w) >= 0;
            int open = !top_at(c, ox, oz, &out) || out < box[2] - MIN_DROP || out > box[3] + MIN_DROP;
            c->tile[t].fringe = !below && open && box[2] > c->ground + MIN_DROP;
        }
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

static int tile_opaque(const ctx *c, int axis, int t);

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
                if (c->solid_only && !tile_opaque(c, axis, t))
                    continue;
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
                if (c->solid_only && !tile_opaque(c, axis, t))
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
            if (c->solid_only && !tile_opaque(c, axis, u))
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
    out->nrm[axis] = c->face_sign;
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
    if (c->face_sign > 0) /* round 4: a front face: its solid is on the -a side */
        near_light_at(c, axis, axis == 0 ? plane - EPS_PLANE : s, axis == 0 ? s : plane - EPS_PLANE,
                      axis == 0 ? plane + EPS_PLANE : s, axis == 0 ? s : plane + EPS_PLANE, y, cs);
    else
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
    nrm[axis] = c->face_sign;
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

/* Round 3: the game paints a floating map's rock points (the stalactites under
 * its fringe) as cut-outs: the atlas leaves the texels between the points
 * transparent, up to three steps above the foot (bg022_01; on bg111_* mostly
 * the lowest two). A new piece in the middle of a wall that borrows such a tile
 * shows sky through it. So the bottom CUT_ROWS tiles of every stock column
 * whose foot hangs on nothing are marked; only a wall's lowest row may take one. */
static void mark_cut(ctx *c)
{
    for (int t = 0; t < c->tris; t++)
        c->tile[t].cut = 0;
    if (!c->floats)
        return;
    for (int t = 0; t < c->tris; t++) {
        const float *n = N(c, t);
        int axis = n[0] >= SIDE_MIN ? 0 : n[2] >= SIDE_MIN ? 2 : -1;
        if (axis < 0)
            continue;
        int sa = axis == 0 ? 2 : 0;
        float s = 0, lo = 1e30f, w[3], pa = P(c, t, 0)[axis];
        for (int i = 0; i < 3; i++)
            s += P(c, t, i)[sa] / 3, lo = fminf(lo, P(c, t, i)[1]);
        /* Walk the column down its own plane to its foot. */
        float foot = lo;
        for (int guard = 0; guard < 256; guard++) {
            int u = side_at(c, axis, +1, s, foot - STEP / 2, 0, pa, w);
            if (u < 0)
                break;
            float ulo = 1e30f;
            for (int i = 0; i < 3; i++)
                ulo = fminf(ulo, P(c, u, i)[1]);
            if (ulo >= foot - 1e-4f)
                break;
            foot = ulo;
        }
        float out, ox = axis == 0 ? pa + EPS_PLANE : s, oz = axis == 0 ? s : pa + EPS_PLANE;
        int open = !top_at(c, ox, oz, &out) || out < foot - MIN_DROP;
        c->tile[t].cut = open && foot > c->ground + MIN_DROP && lo < foot + CUT_ROWS * STEP - MIN_DROP;
    }
}

/* Round 3: a tile to show in place of cut-out tile t, in the middle of a new
 * wall: the first tile above the cut-out rows on t's own column, else the
 * nearest whole tile along the axis that is not cut out (the map's edge
 * preferred). -1 if none. */
/* Round 5: does tile t (or the other triangle of its tile) show sky through it? */
static int holey_tile(const ctx *c, int axis, int t)
{
    if (!c->holey || !(T34_MODE & 65536))
        return 0;
    if (c->holey[t])
        return 1;
    int u = tile_partner(c, axis, t);
    return u >= 0 && c->holey[u];
}

static int solid_tile(const ctx *c, int axis, int t)
{
    int sa = axis == 0 ? 2 : 0;
    float s = 0, w[3], pa = P(c, t, 0)[axis];
    for (int i = 0; i < 3; i++)
        s += P(c, t, i)[sa] / 3;
    for (int guard = 0, u = t; guard < 64 && u >= 0; guard++) {
        float box[4];
        tile_box(c, axis, u, box);
        u = side_at(c, axis, +1, s, box[3] + STEP / 2, 0, pa, w);
        if (u >= 0 && !c->tile[u].cut && !c->tile[u].roof && !holey_tile(c, axis, u))
            return u;
    }
    const strip *st = &c->side[axis ? 1 : 0][0];
    int best = -1;
    float best_score = 1e30f;
    for (int ring = 0; ring <= MATCH_RING && ring < st->n; ring++)
        for (int dir = -1; dir <= 1; dir += 2) {
            int k = (int)floorf(s - st->s0) + dir * ring;
            if (k < 0 || k >= st->n || (ring == 0 && dir > 0))
                continue;
            for (int i = st->start[k]; i < st->start[k + 1]; i++) {
                int u = st->idx[i];
                if (c->tile[u].cut || c->tile[u].roof || !c->tile[u].full || holey_tile(c, axis, u))
                    continue;
                float cs = 0;
                for (int j = 0; j < 3; j++)
                    cs += P(c, u, j)[sa] / 3;
                float score = (cs - s) * (cs - s) + fabsf(P(c, u, 0)[axis] - pa) * 0.01f;
                if (score < best_score)
                    best_score = score, best = u;
            }
        }
    return best;
}

/* Ticket 34: the fringe tile for the lowest piece of a wall ending on nothing
 * under a floating map. The far side's own fringe at s if it has one, else the
 * nearest fringe tile along the axis, preferring the far side's plane. */
static int fringe_tile(const ctx *c, int axis, float plane, float s, int src)
{
    const strip *st = &c->side[axis ? 1 : 0][0];
    int sa = axis == 0 ? 2 : 0, best = -1;
    float like = src >= 0 ? P(c, src, 0)[axis] : NAN, best_score = 1e30f;
    for (int ring = 0; ring <= MATCH_RING && ring < st->n; ring++) {
        for (int dir = -1; dir <= 1; dir += 2) {
            int k = (int)floorf(s - st->s0) + dir * ring;
            if (k < 0 || k >= st->n || (ring == 0 && dir > 0))
                continue;
            for (int i = st->start[k]; i < st->start[k + 1]; i++) {
                int t = st->idx[i];
                if (!c->tile[t].fringe || c->tile[t].roof)
                    continue;
                float cs = 0;
                for (int j = 0; j < 3; j++)
                    cs += P(c, t, j)[sa] / 3;
                float pa = P(c, t, 0)[axis], ds = cs - s, da = pa - plane;
                float score = ds * ds * 4.0f + fabsf(da) * 0.01f;
                if (like == like && fabsf(pa - like) > EPS_PLANE)
                    score += 2.0f;
                if (score < best_score)
                    best_score = score, best = t;
            }
        }
    }
    return best;
}

/* Ticket 59: on a staircase map, the tile for a piece of a new wall or front
 * face whose block ends at foot: the game paints its own sides from the foot
 * up, a crumbling fringe whose lowest row is mostly rock points, so a piece in
 * the STAIR_ROWS rows above the foot takes the tile as many rows up the nearest
 * fringe column (fringe_tile) from its foot. Not that column's top row, whose
 * edge paint belongs to a top; above the bottom row, no tile with cut-out
 * texels (solid_tile). -1: none (the piece is picked as before). */
#define STAIR_ROWS 4
static int stair_fringe(const ctx *c, int axis, float plane, float cs, float cy, float foot, int src)
{
    int k = (int)floorf((cy - foot) / STEP);
    if (k < 0 || k >= STAIR_ROWS)
        return -1;
    int u = fringe_tile(c, axis, plane, cs, src), sa = axis == 0 ? 2 : 0;
    if (u < 0)
        return -1;
    float s = 0, pa = P(c, u, 0)[axis], box[4], w[3];
    for (int i = 0; i < 3; i++)
        s += P(c, u, i)[sa] / 3;
    for (int j = 0; j < k && u >= 0; j++) {
        tile_box(c, axis, u, box);
        u = side_at(c, axis, +1, s, box[3] + STEP / 2, 0, pa, w);
    }
    if (u < 0 || c->tile[u].roof)
        return -1;
    tile_box(c, axis, u, box);
    if (side_at(c, axis, +1, s, box[3] + STEP / 2, 0, pa, w) < 0)
        return -1;
    /* the rock points stay on the bottom row: above it, a tile with cut-out texels would show the sky
       through the wall, so the first solid tile up that column takes its place */
    return k > 0 && (c->tile[u].cut || holey_tile(c, axis, u)) ? solid_tile(c, axis, u) : u;
}

/* Round 6: the nearest game triangle along d from p (-1: none), and how far.
 * Ties go to the lowest triangle number. */
static void ray_test(const ctx *c, int t, const float p[3], const float d[3], int *best, float *bt)
{
    {
        const float *a = P(c, t, 0), *b = P(c, t, 1), *e = P(c, t, 2);
        float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {e[0] - a[0], e[1] - a[1], e[2] - a[2]};
        float h[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
        float det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
        if (fabsf(det) < 1e-9f)
            return;
        float inv = 1.0f / det, sv[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
        float u = inv * (sv[0] * h[0] + sv[1] * h[1] + sv[2] * h[2]);
        if (u < 0 || u > 1)
            return;
        float q[3] = {sv[1] * e1[2] - sv[2] * e1[1], sv[2] * e1[0] - sv[0] * e1[2], sv[0] * e1[1] - sv[1] * e1[0]};
        float v = inv * (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]);
        if (v < 0 || u + v > 1)
            return;
        float tt = inv * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]);
        if (tt > 1e-3f && (tt < *bt || (tt == *bt && t < *best)))
            *bt = tt, *best = t;
    }
}

/* The game's triangles by the grid cells their footprint overlaps (with a
 * thousandth to spare), for the pit test's level rays. Built on first use. */
static int *mg_start, *mg_idx;
static int mg_build(const ctx *c)
{
    const grid *g = &c->tops;
    int nc = g->w * g->d;
    if (!(mg_start = calloc((size_t)nc + 2, sizeof(int))))
        return -1;
    int *fill = NULL;
    for (int pass = 0; pass < 2; pass++) {
        for (int t = 0; t < c->tris; t++) {
            float x0 = 1e30f, x1 = -1e30f, z0 = 1e30f, z1 = -1e30f;
            for (int j = 0; j < 3; j++)
                x0 = fminf(x0, P(c, t, j)[0]), x1 = fmaxf(x1, P(c, t, j)[0]), z0 = fminf(z0, P(c, t, j)[2]),
                z1 = fmaxf(z1, P(c, t, j)[2]);
            int ax = (int)floorf(x0 - g->x0 - 1e-3f), bx = (int)floorf(x1 - g->x0 + 1e-3f);
            int az = (int)floorf(z0 - g->z0 - 1e-3f), bz = (int)floorf(z1 - g->z0 + 1e-3f);
            for (int z = az < 0 ? 0 : az; z <= bz && z < g->d; z++)
                for (int x = ax < 0 ? 0 : ax; x <= bx && x < g->w; x++) {
                    if (!pass)
                        mg_start[z * g->w + x + 1]++;
                    else
                        mg_idx[mg_start[z * g->w + x] + fill[z * g->w + x]++] = t;
                }
        }
        if (!pass) {
            for (int i = 0; i < nc; i++)
                mg_start[i + 1] += mg_start[i];
            mg_idx = malloc(sizeof(int) * (size_t)(mg_start[nc] + 1));
            fill = calloc((size_t)nc + 1, sizeof(int));
            if (!mg_idx || !fill) {
                free(fill), free(mg_idx), free(mg_start), mg_idx = mg_start = NULL;
                return -1;
            }
        }
    }
    free(fill);
    return 0;
}

/* d is level and along an axis: the cells the ray crosses, nearest first, until
 * a hit nearer than the next cell (or none within reach: past it the caller
 * takes any hit as none). */
static int r6_ray_first(const ctx *c, const float p[3], const float d[3], float *dist, float reach)
{
    int best = -1;
    float bt = 1e30f;
    const grid *g = &c->tops;
    int axis = d[0] != 0 ? 0 : 2;
    if (d[1] != 0 || d[axis == 0 ? 2 : 0] != 0 || (!mg_start && mg_build(c) < 0)) {
        for (int t = 0; t < c->tris; t++)
            ray_test(c, t, p, d, &best, &bt);
        *dist = bt;
        return best;
    }
    float dir = d[axis], o = axis == 0 ? g->x0 : g->z0;
    int n = axis == 0 ? g->w : g->d, k = (int)floorf(p[axis] - o);
    int other = axis == 0 ? (int)floorf(p[2] - g->z0) : (int)floorf(p[0] - g->x0);
    int on = axis == 0 ? g->d : g->w;
    if (other >= 0 && other < on)
        for (k = k < 0 ? (dir > 0 ? 0 : -1) : k >= n ? (dir > 0 ? n : n - 1) : k; k >= 0 && k < n; k += dir > 0 ? 1 : -1) {
            /* the near boundary of this cell: nothing in it or past it is nearer than that */
            float enter = dir > 0 ? o + (float)k - p[axis] : p[axis] - (o + (float)k + 1);
            if (enter - 2e-3f > bt || enter - 2e-3f > reach)
                break;
            int cell = axis == 0 ? other * g->w + k : k * g->w + other;
            for (int i = mg_start[cell]; i < mg_start[cell + 1]; i++)
                ray_test(c, mg_idx[i], p, d, &best, &bt);
        }
    *dist = bt;
    return best;
}

/* Round 6: is the point inside a pit, closed round in plan by the game's own
 * sides facing into it (a round hole through the island)? Not so past a
 * tower's corner, where the air in front is open on some side. */
static int r6_in_pit(const ctx *c, const float p[3], int first)
{
    static const float all[4][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    float dirs[4][3];
    for (int k = 0; k < 4; k++) /* the direction behind the piece first: most pieces stop there */
        memcpy(dirs[k], all[(k + first) % 4], sizeof dirs[k]);
    for (int k = 0; k < 4; k++) {
        float dist;
        int t = r6_ray_first(c, p, dirs[k], &dist, 12);
        if (t < 0 || dist > 12) {
            return 0;
        }
        const float *n = N(c, t);
        if (fabsf(n[1]) > 0.6f || n[0] * dirs[k][0] + n[2] * dirs[k][2] > -0.2f)
            return 0;
        /* round: off the axis or sloped, not a building's straight side */
        float hl = sqrtf(n[0] * n[0] + n[2] * n[2]);
        if (fabsf(n[1]) < 0.15f && (fabsf(n[0]) >= 0.97f * hl || fabsf(n[2]) >= 0.97f * hl))
            return 0;
    }
    return 1;
}

/* ... at every one of five points across the piece and two heights, and
 * only in a pit. */
static int r6_offax_piece(const ctx *c, int axis, int sign, float plane, const float (*poly)[2], int n)
{
    if (!(T34_MODE & 131072) || !c->floats)
        return 0;
    float s0 = 1e30f, s1 = -1e30f, y0 = 1e30f, y1 = -1e30f;
    for (int i = 0; i < n; i++)
        s0 = fminf(s0, poly[i][0]), s1 = fmaxf(s1, poly[i][0]), y0 = fminf(y0, poly[i][1]), y1 = fmaxf(y1, poly[i][1]);
    float cs = (s0 + s1) / 2, cy = (y0 + y1) / 2, p[3];
    p[axis] = plane + (float)sign * 0.3f, p[axis ? 0 : 2] = cs, p[1] = cy;
    /* behind the piece: +a for a -a wall (sign -1), -a for a front */
    int first = (axis ? 2 : 0) + (sign < 0 ? 0 : 1);
    int pit = r6_in_pit(c, p, first);
    return pit;
}

static void r8_fill_rest(ctx *c, int axis, float plane, const float (*poly)[2], int n, int src, const poly_set *got);
/* Ticket 48: is a cell on either side of plane at s one whose base the user cut? */
static int cut_beside(const ctx *c, int axis, float plane, float s)
{
    for (int d = -1; d <= 1; d += 2) {
        int cell = cell_at(c, axis == 0 ? plane + d * EPS_PLANE : s, axis == 0 ? s : plane + d * EPS_PLANE);
        if (cell >= 0 && c->cut_cell[cell])
            return 1;
    }
    return 0;
}
static void emit_piece_tile(ctx *c, int axis, float plane, const float (*poly)[2], int n, float floor_y)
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
    /* Ticket 48: beside a cut the off-axis faces of the pit may be the game's own below the
       cut, which a turned view leaves out: the piece stays */
    if (r6_offax_piece(c, axis, -1, plane, poly, n) && !(c->cut_cell && cut_beside(c, axis, plane, cs))) {
        c->r6_offax++;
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
    float piece_lo = 1e30f;
    for (int i = 0; i < n; i++)
        piece_lo = fminf(piece_lo, poly[i][1]);
    int ft = -1;
    if (c->stair && c->float_foot == c->float_foot && (c->flags & HS_MATCH_EDGES))
        ft = stair_fringe(c, axis, plane, cs, cy, c->float_foot, src);
    else if (c->float_foot == c->float_foot && piece_lo < c->float_foot + 1e-3f && (c->flags & HS_MATCH_EDGES) &&
        !(T34_MODE & 4) && !(r8_mode(c) & 8))
        ft = fringe_tile(c, axis, plane, cs, src);
    /* Ticket 59: on a staircase map, the bottom row keeps its rock points as laid */
    int stair_foot = ft >= 0 && c->stair && floorf((cy - c->float_foot) / STEP) == 0;
    if (ft >= 0) {
        /* Ticket 34: the lowest tile of a wall ending on nothing under a
         * floating map is the fringe's own lowest tile (its rock points). */
        c->t34_fringe++;
        src = ft;
        lay_over(c, axis, src, cs, cy, &off_s, &off_y);
        laid = 1;
    } else if (src >= 0 && (c->flags & HS_MATCH_EDGES) && cy < floor_y) {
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
    if (c->floats && ft < 0 && src >= 0 && (c->tile[src].cut || holey_tile(c, axis, src)) && !(T34_MODE & 1024)) {
        /* Round 3: not a wall's lowest row: no cut-out rock points here. */
        int alt = solid_tile(c, axis, src);
        if (alt >= 0) {
            src = alt;
            lay_over(c, axis, src, cs, cy, &off_s, &off_y);
            laid = 1;
            c->t34_opaque++;
        }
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
    else if ((c->cut_cell && cut_beside(c, axis, plane, cs)) || (c->stair && !stair_foot))
        /* Ticket 48: beside a cut, the tile a piece is laid over can be one triangle (a
           rock point's tip); the rest of the piece takes a whole tile, as a front's does.
           Ticket 59: so on a staircase map above the bottom row (bg111_01 12,1 at 180) */
        r8_fill_rest(c, axis, plane, poly, n, src, &got);
}

/* Ticket 46: is texel (u, v) one the game cuts out (see-through)? */
static int cut_texel(const ctx *c, float u, float v)
{
    int x = (int)floorf(u * HS_ATLAS_W), y = (int)floorf(v * HS_ATLAS_H);
    x = x < 0 ? 0 : x >= HS_ATLAS_W ? HS_ATLAS_W - 1 : x, y = y < 0 ? 0 : y >= HS_ATLAS_H ? HS_ATLAS_H - 1 : y;
    return c->alpha[(size_t)y * HS_ATLAS_W + (size_t)x] == 0;
}

/* Ticket 46: the game's face pointing +axis beyond plane at (s, y), as side_at
 * gives it, or else an off-axis one (a tower's rounded corner) there; -1 if none. */
static int face_behind(const ctx *c, int axis, float plane, float s, float y, float w[3])
{
    int f = side_at(c, axis, +1, s, y, plane, NAN, w);
    if (f >= 0)
        return f;
    int sa = axis == 0 ? 2 : 0, ax = axis ? 1 : 0;
    for (int i = 0; i < c->nslant[ax]; i++) {
        int t = c->slant[ax][i];
        if (fmaxf(P(c, t, 0)[axis], fmaxf(P(c, t, 1)[axis], P(c, t, 2)[axis])) <= plane + EPS_PLANE)
            continue;
        float a[2] = {P(c, t, 0)[sa], P(c, t, 0)[1]}, b[2] = {P(c, t, 1)[sa], P(c, t, 1)[1]},
              d[2] = {P(c, t, 2)[sa], P(c, t, 2)[1]}, q[2] = {s, y};
        if (bary(a, b, d, q, w) && inside(w))
            return t;
    }
    return -1;
}

/* Ticket 46: how many of the sample points of the piece just emitted (new
 * vertices from..to, a wall facing -axis at plane) show the sky through a
 * cut-out texel where the game would not: where the game's own face behind the
 * piece (face_behind) is not cut out at the same place, or where it has none
 * there, except in the lowest piece of a span, a wall's foot, where a fringe
 * may hang as under the game's own sides. A piece that mirrors its far side's
 * tile shows only that face's own see-through (a window, an arch, a fringe). A
 * tile borrowed from elsewhere (earth, a re-sourced misfit, a piece with no
 * face behind it) can be a see-through one: a fringe's rock points, or a tile
 * the atlas leaves transparent under its fringe. */
static int piece_holes(const ctx *c, int axis, float plane, int from, int to)
{
    int sa = axis == 0 ? 2 : 0, holes = 0;
    for (int i = from; i + 2 < to; i += 3) {
        const hs_vertex *a = &c->ov[i];
        for (int p = 0; p <= 16; p++)
            for (int q = 0; p + q <= 16; q++) { /* points inside the triangle, off its edges */
                float w0 = (0.5f + (float)p) / 17.5f, w1 = (0.5f + (float)q) / 17.5f, w2 = 1 - w0 - w1;
                if (!cut_texel(c, w0 * a[0].uv[0] + w1 * a[1].uv[0] + w2 * a[2].uv[0],
                               w0 * a[0].uv[1] + w1 * a[1].uv[1] + w2 * a[2].uv[1]))
                    continue;
                float s = w0 * a[0].pos[sa] + w1 * a[1].pos[sa] + w2 * a[2].pos[sa];
                float y = w0 * a[0].pos[1] + w1 * a[1].pos[1] + w2 * a[2].pos[1], w[3];
                int f = face_behind(c, axis, plane, s, y, w);
                if (f < 0) {
                    holes += !c->span_foot;
                    continue;
                }
                const hs_vertex *b = &c->v[3 * f];
                holes += !cut_texel(c, w[0] * b[0].uv[0] + w[1] * b[1].uv[0] + w[2] * b[2].uv[0],
                                    w[0] * b[0].uv[1] + w[1] * b[1].uv[1] + w[2] * b[2].uv[1]);
            }
    }
    return holes;
}

/* One piece of new face (see emit_piece_tile). Ticket 46: on a map that stands
 * on the ground, a piece that shows the sky where the game would not
 * (piece_holes) is built again with tiles that have no cut-out texel at all,
 * chosen as before among those; if that finds none, or still shows holes, the
 * first build stands. Without the atlas's cut-out mask, and on every piece that
 * shows no hole, the output is the same as before. A floating map keeps round
 * 8's walls as they are (ticket 34, accepted): round 3 already gives its walls
 * solid tiles mid-wall (solid_tile); this rule there would close a few more
 * small holes but count 47 more pixels of wall behind rounded corners on
 * bg111_05 in ticket 34's checker. */
static void emit_piece(ctx *c, int axis, float plane, const float (*poly)[2], int n, float floor_y)
{
    int before = c->on;
    emit_piece_tile(c, axis, plane, poly, n, floor_y);
    if (!c->alpha || c->floats || c->on == before || !piece_holes(c, axis, plane, before, c->on))
        return;
    int was = c->on;
    hs_stats st = c->st;
    c->solid_only = 1;
    emit_piece_tile(c, axis, plane, poly, n, floor_y);
    c->solid_only = 0;
    c->st = st;
    if (c->on == was || piece_holes(c, axis, plane, was, c->on)) {
        c->on = was;
        return;
    }
    int nv = c->on - was;
    memmove(&c->ov[before], &c->ov[was], sizeof(hs_vertex) * (size_t)nv);
    memmove(&c->ocs[before], &c->ocs[was], sizeof(hs_colour_src) * (size_t)nv);
    memmove(&c->osrc[before / 3], &c->osrc[was / 3], sizeof(uint32_t) * (size_t)(nv / 3));
    if (c->flags & HS_RECORD_TILES)
        memmove(&c->oshow[before / 3], &c->oshow[was / 3], sizeof(hs_edit) * (size_t)(nv / 3));
    c->on = before + nv;
    c->st.seethrough++;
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
        c->span_foot = k == k0;
        if (n >= 3)
            emit_piece(c, axis, plane, (const float (*)[2])b, n, floor_y);
    }
    c->span_foot = 0;
}

static int cmp_float(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

/* Ticket 46, round 2: is there a rounded corner of the game's (an off-axis side)
 * within a cell of (x, z), standing somewhere between heights lo and hi? */
static int round_under(const ctx *c, float x, float z, float lo, float hi)
{
    for (int i = 0; i < c->nround; i++) {
        const float *a = P(c, c->round[i], 0), *b = P(c, c->round[i], 1), *d = P(c, c->round[i], 2);
        if (fmaxf(a[1], fmaxf(b[1], d[1])) <= lo + MIN_DROP || fminf(a[1], fminf(b[1], d[1])) >= hi - MIN_DROP)
            continue;
        if (fminf(a[0], fminf(b[0], d[0])) > x + 1 || fmaxf(a[0], fmaxf(b[0], d[0])) < x - 1 ||
            fminf(a[2], fminf(b[2], d[2])) > z + 1 || fmaxf(a[2], fmaxf(b[2], d[2])) < z - 1)
            continue;
        return 1;
    }
    return 0;
}

/* Ticket 46, round 2: does a top of the game's over the grid cell at (x, z), as high
 * as y or higher, show the sky through somewhere (a cut-out texel at a point of a
 * grid inside it)? */
static int cell_seethru(ctx *c, float x, float z, float y)
{
    const grid *g = &c->tops;
    int cx = (int)floorf(x - g->x0), cz = (int)floorf(z - g->z0);
    if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->d)
        return 0;
    int cell = cz * g->w + cx;
    for (int k = g->start[cell]; k < g->start[cell + 1]; k++) {
        int t = g->idx[k];
        if (fmaxf(P(c, t, 0)[1], fmaxf(P(c, t, 1)[1], P(c, t, 2)[1])) < y)
            continue;
        if (c->holed[t] == 2) {
            const hs_vertex *a = &c->v[3 * t];
            c->holed[t] = 0;
            for (int p = 0; p <= 16 && !c->holed[t]; p++)
                for (int q = 0; p + q <= 16 && !c->holed[t]; q++) {
                    float w0 = (0.5f + (float)p) / 17.5f, w1 = (0.5f + (float)q) / 17.5f, w2 = 1 - w0 - w1;
                    c->holed[t] = (signed char)cut_texel(c, w0 * a[0].uv[0] + w1 * a[1].uv[0] + w2 * a[2].uv[0],
                                                         w0 * a[0].uv[1] + w1 * a[1].uv[1] + w2 * a[2].uv[1]);
                }
        }
        if (c->holed[t])
            return 1;
    }
    return 0;
}

/* Ticket 46, round 2: the foot of a new face of top U whose neighbour across the
 * plane has its top at L (read at (x, z) just across the plane), where a turned view
 * sees the neighbour lower. Two cases, both open sky through the map before:
 * - An invisible top (is_lid) over nothing: the face goes down to the ground. The
 *   town maps paint a house's roof on flat tops and leave a cell beside it as such
 *   a top (bg000_50). Not a chimney's mouth (a top under half a cell wide), which
 *   the roof's faces hide, and not past the map's edge (an eave over the outside,
 *   bg000_0C): the map goes on beyond it, a top that isn't a lid within three cells
 *   further across.
 * - Two tops, across a whole cell line: under the neighbour's top there is another
 *   one half a step or more below it and U, and the space between them can be seen
 *   into. The higher top is see-through somewhere over that cell (a castle's
 *   parapet painted on a top over the walk, bg003_01), or it overhangs a rounded
 *   corner of the game's (a tower's square top, bg014_01, the bg105 maps). The
 *   face goes down to the lower top. Under a roof (a house's flat top under its
 *   slopes) none of these holds, and nothing changes.
 * Only on a map that stands on the ground, with the cut-out mask (c->lid); else,
 * and wherever neither case holds, the foot is L as before. */
static float open_foot(ctx *c, int axis, float plane, float x, float z, float U, float L)
{
    float y, h;
    if (fabsf(plane - roundf(plane)) < EPS_PLANE) { /* the partial cells of ticket 25 are ground already */
        const grid *g = &c->tops;
        int cx = (int)floorf(x - g->x0), cz = (int)floorf(z - g->z0);
        if (cx >= 0 && cz >= 0 && cx < g->w && cz < g->d && g->part[cz * g->w + cx])
            return L;
    }
    int t = top_tri(c, x, z, &h), lid = t >= 0 && is_lid(c, t) && top_seen(c, x, z, INFINITY, &y) < 0;
    if (lid) { /* an invisible top over nothing, unless a chimney's mouth */
        float w = 1e30f;
        for (int k = 0; k < 3; k += 2) /* the narrower of its two extents along x and z */
            w = fminf(w, fmaxf(P(c, t, 0)[k], fmaxf(P(c, t, 1)[k], P(c, t, 2)[k])) - fminf(P(c, t, 0)[k], fminf(P(c, t, 1)[k], P(c, t, 2)[k])));
        if (w < 0.45f)
            return L;
        int k = 1;
        for (; k <= 3; k++)
            if (top_seen(c, axis == 0 ? x - (float)k : x, axis == 0 ? z : z - (float)k, INFINITY, &h) >= 0)
                break;
        if (k > 3)
            return L;
        y = c->ground;
    } else if (fabsf(plane - roundf(plane)) >= EPS_PLANE || top_seen(c, x, z, fminf(U, L) - STEP / 2, &y) < 0 ||
               !(cell_seethru(c, x, z, fminf(U, L) - MIN_DROP) || round_under(c, x, z, y, fminf(U, L))))
        return L;
    y = fmaxf(y, c->ground);
    if (y >= L - MIN_DROP)
        return L;
    c->st.opened++;
    return y;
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
        int only_under = 0;
        for (int j = 0; j < 2; j++) {
            float s = j ? s1 - d : s0 + d;
            float x = axis == 0 ? plane + EPS_PLANE : s, z = axis == 0 ? s : plane + EPS_PLANE;
            if (!top_at(c, x, z, &in[j])) {
                /* Ticket 48: a block whose top doesn't reach this edge (a rock, a
                   slope) still stands there under the base's top; beside a cut its
                   side below the cut is closed (only that, see below) */
                int oc = c->cut_cell ? cell_at(c, x, z) : -1, nc;
                if (oc < 0 || c->bot[oc] != c->bot[oc] ||
                    (nc = cell_at(c, axis == 0 ? plane - EPS_PLANE : s, axis == 0 ? s : plane - EPS_PLANE)) < 0 ||
                    !c->cut_cell[nc])
                    goto next;
                in[j] = c->cut_top[oc], only_under = 1;
            }
            x = axis == 0 ? plane - EPS_PLANE : s, z = axis == 0 ? s : plane - EPS_PLANE;
            if (!ground_beyond(c, plane, x, z, &out[j]) || out[j] < c->ground)
                out[j] = c->ground;
            int eave = out[j] >= in[j] - MIN_DROP && eave_foot(c, axis, plane, s, &out[j]);
            if (!eave && c->lid)
                out[j] = open_foot(c, axis, plane, x, z, in[j], out[j]);
        }
        /* Stretch the samples, taken just inside the stretch, to its ends. */
        float span = (s1 - d) - (s0 + d), su = (in[1] - in[0]) / span, sl = (out[1] - out[0]) / span;
        float U0 = in[0] - su * d, U1 = in[1] + su * d, L0 = out[0] - sl * d, L1 = out[1] + sl * d;
        /* Ticket 34: on a floating map the wall ends at its solid's own
         * underside, and below the solid across the plane, if that one's
         * underside is higher, it closes the rest of its own solid. */
        float sm = (s0 + s1) * 0.5f;
        float bc = bottom_at(c, axis == 0 ? plane + EPS_PLANE : sm, axis == 0 ? sm : plane + EPS_PLANE);
        c->float_foot = NAN;
        float nx = axis == 0 ? plane - EPS_PLANE : sm, nz = axis == 0 ? sm : plane - EPS_PLANE, ny;
        int ncell = cell_at(c, nx, nz);
        /* Ticket 48: a solid standing at the map's lowest point gets its wall under a
           neighbour whose base the user cut (elsewhere such a wall never arises) */
        /* Ticket 59: on a staircase map too, where the game's tall walls reach the lowest point under
           shallower blocks */
        if (bc > c->ground + MIN_DROP || (c->cut_cell && ncell >= 0 && c->cut_cell[ncell]) || c->stair) {
            if (ground_beyond(c, plane, nx, nz, &ny) && ncell >= 0 && c->bot[ncell] == c->bot[ncell] &&
                c->bot[ncell] > bc + MIN_DROP && !(T34_MODE & 2)) {
                float bn = c->bot[ncell], V0 = fminf(bn, U0), V1 = fminf(bn, U1);
                if (V0 > bc + MIN_DROP || V1 > bc + MIN_DROP) {
                    c->float_foot = bc;
                    c->t34_under++;
                    emit_span(c, axis, plane, s0, s1, bc, bc, fmaxf(V0, bc), fmaxf(V1, bc));
                }
            }
            if (only_under)
                continue;
            if (L0 < bc - MIN_DROP || L1 < bc - MIN_DROP) {
                L0 = fmaxf(L0, bc), L1 = fmaxf(L1, bc);
                c->float_foot = bc;
                c->t34_cut++;
            } else {
                c->float_foot = NAN;
            }
        }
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

/* ---- round 4: front faces closing the blocks ---- */

/* One piece of front face (pointing +a) on plane, in (s, y). It continues the
 * game's own side above it, in the same column: the lowest row of the face takes
 * the fringe's lowest tile (the rock points), the rows above a solid tile of
 * that column. Not mirrored: it faces the same way as the tile it copies. */
/* Round 8 (T34_R8 & 4): what a front piece's tile left uncovered. A piece takes
 * its picture from a tile of the game's side; where that spot of the side is
 * not a whole cell by a step (a single triangle at a spike's tip, a strip laid
 * on the slant), part of the piece got nothing and stayed open: small slots of
 * sky in the wall. The rest takes the nearest whole, solid tile. */
static int tri_opaque(const ctx *c, int t);
static int r8_full_tile(const ctx *c, int axis, float s, float pa)
{
    const strip *st = &c->side[axis ? 1 : 0][0];
    int sa = axis == 0 ? 2 : 0, best = -1;
    float best_score = 1e30f;
    for (int ring = 0; ring <= MATCH_RING && ring < st->n && best < 0; ring++)
        for (int dir = -1; dir <= 1; dir += 2) {
            int k = (int)floorf(s - st->s0) + dir * ring;
            if (k < 0 || k >= st->n || (ring == 0 && dir > 0))
                continue;
            for (int i = st->start[k]; i < st->start[k + 1]; i++) {
                int u = st->idx[i];
                if (c->tile[u].cut || c->tile[u].roof || !c->tile[u].full || holey_tile(c, axis, u) || (c->alpha && !tri_opaque(c, u)))
                    continue;
                int p = tile_partner(c, axis, u);
                if (p < 0 || (c->alpha && !tri_opaque(c, p)))
                    continue;
                float cs = 0;
                for (int j = 0; j < 3; j++)
                    cs += P(c, u, j)[sa] / 3;
                float score = (cs - s) * (cs - s) + fabsf(P(c, u, 0)[axis] - pa) * 0.01f;
                if (score < best_score)
                    best_score = score, best = u;
            }
        }
    return best;
}
static int r8_rest_n;
static void r8_fill_rest(ctx *c, int axis, float plane, const float (*poly)[2], int n, int src, const poly_set *got)
{
    float covered = 0;
    for (int i = 0; i < got->n; i++)
        covered += fabsf(poly_area((const float (*)[2])got->p[i], got->m[i]));
    if (fabsf(poly_area(poly, n)) - covered < MIN_REST)
        return;
    poly_set rest, next;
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
        float a = poly_area(f, rest.m[j]), fs = 0, fy = 1e30f;
        if (fabsf(a) < MIN_REST)
            continue;
        for (int i = 0; i < rest.m[j]; i++)
            fs += f[i][0] / (float)rest.m[j], fy = fminf(fy, f[i][1]);
        int t = r8_full_tile(c, axis, fs, P(c, src, 0)[axis]);
        if (t < 0)
            continue;
        /* lay the whole tile over the piece's own cell and step */
        float off_s, off_y;
        lay_over(c, axis, t, fs, fy + 1e-4f, &off_s, &off_y);
        if ((c->flags & HS_RECORD_TILES) && c->cur_show.kind) /* the tile it shows here (ticket 48) */
            c->cur_show.src_plane = P(c, t, 0)[axis], c->cur_show.src_s = (int)floorf(fs + off_s),
            c->cur_show.src_k = (int)floorf((fy + 1e-4f + off_y) / STEP);
        poly_set more;
        emit_from(c, axis, plane, f, rest.m[j], P(c, t, 0)[axis], off_s, off_y, NULL, 0, &more);
        r8_rest_n++;
    }
}

/* Ticket 48: a front face's tile, for the editor (HS_RECORD_TILES): named like a
 * -a face's, with front set; it shows side tile src of the game's +a sides, laid
 * so that the piece at (cs, cy) shifted by (off_s, off_y) lies on it. A backing
 * (off the cell line, behind the game's see-through tiles) gets no name: it is
 * never seen whole, so it isn't painted. */
static void front_show(ctx *c, int axis, float plane, float cs, float cy, int src, float off_s, float off_y)
{
    hs_edit *e = &c->cur_show;
    memset(e, 0, sizeof *e);
    if (src < 0 || fabsf(plane - roundf(plane)) > 1e-3f)
        return;
    e->axis = axis, e->front = 1, e->plane = plane, e->s = (int)floorf(cs), e->k = (int)floorf(cy / STEP);
    e->kind = HS_SRC_SIDE, e->src_axis = axis, e->src_sign = 1, e->src_plane = P(c, src, 0)[axis];
    e->src_s = (int)floorf(cs + off_s), e->src_k = (int)floorf((cy + off_y) / STEP);
}

static void emit_front_piece(ctx *c, int axis, float plane, const float (*poly)[2], int n, float lo, float hi)
{
    if (c->flags & HS_RECORD_TILES) /* named below, once its tile is known (ticket 48) */
        memset(&c->cur_show, 0, sizeof c->cur_show);
    float cs = 0, cy = 0, piece_lo = 1e30f, w[3];
    for (int i = 0; i < n; i++)
        cs += poly[i][0] / (float)n, cy += poly[i][1] / (float)n, piece_lo = fminf(piece_lo, poly[i][1]);
    if (r6_offax_piece(c, axis, +1, plane, poly, n) && !(c->cut_cell && cut_beside(c, axis, plane, cs))) { /* ticket 48: see emit_piece_tile */
        c->r6_offax++;
        return;
    }
    int src = -1;
    for (float y = hi + STEP / 2; y < hi + 16 * STEP && src < 0; y += STEP / 2)
        src = side_at(c, axis, +1, cs, y, 0, plane, w);
    if (src < 0 && (src = nearest_side(c, axis, plane, cs, cy)) < 0)
        return;
    /* Rock, whatever the column above shows (a waterfall, a window): the
     * nearest fringe column's lowest tile (its rock points) on the face's
     * lowest row, the first solid tile above that fringe's cut-out rows on the
     * rows above. */
    int ft = fringe_tile(c, axis, plane, cs, src), sf = c->stair && lo > -1e29f ? stair_fringe(c, axis, plane, cs, cy, lo, src) : -1;
    if (sf >= 0)
        src = sf, c->t34_fringe++;
    else if (ft >= 0 && piece_lo < lo + 1e-3f && !(r8_mode(c) & 8))
        src = ft, c->t34_fringe++;
    else if (ft >= 0) {
        int alt = solid_tile(c, axis, ft);
        src = alt >= 0 ? alt : ft, c->t34_opaque++;
    } else if (c->tile[src].cut || holey_tile(c, axis, src)) {
        int alt = solid_tile(c, axis, src);
        if (alt >= 0)
            src = alt, c->t34_opaque++;
    }
    float off_s, off_y;
    lay_over(c, axis, src, cs, cy, &off_s, &off_y);
    float centre[2] = {floorf(cs + off_s) + 0.5f, (floorf((cy + off_y) / STEP) + 0.5f) * STEP};
    if (c->flags & HS_RECORD_TILES)
        front_show(c, axis, plane, cs, cy, src, off_s, off_y);
    poly_set got;
    c->face_sign = 1;
    emit_from(c, axis, plane, poly, n, P(c, src, 0)[axis], off_s, off_y, centre, 0, &got);
    if (r8_mode(c) & 4)
        r8_fill_rest(c, axis, plane, poly, n, src, &got);
    c->face_sign = -1;
    c->t34_front_pieces++;
}

/* Every cell's block (from its top down to its underside, c->bot) is closed on
 * its +x and +z sides by the game's own side; where that side ends higher than
 * the block (build_bottoms kept the depth, c->ffoot), a front face closes the
 * rest, from the block's underside up to the game's side, cut at whole steps. */
/* Round 8 (T34_R8 & 2): a front face fills exactly what the game's side leaves
 * open on the cell's side, from the underside up to the game's side: in each
 * eighth of the cell, up to the higher of the side's feet at its two ends (a
 * level top, not a slope between them), minus the game's triangles kept on that
 * plane. A foot cut on the diagonal (the game's side ending in one triangle) is
 * filled under, so the wall ends level; nothing overlaps the game's faces. */
static void r8_front_exact(ctx *c, int axis, float plane, float s0, const float *fo, float lo, float hi)
{
    const strip *st = &c->side[axis ? 1 : 0][0];
    int sa = axis == 0 ? 2 : 0;
    int k0 = (int)floorf(lo / STEP + 1e-3f), k1 = (int)ceilf(hi / STEP - 1e-3f);
    for (int j = 0; j + 1 < NOUT; j++) {
        float sa_ = s0 + (float)j / (NOUT - 1), sb_ = s0 + (float)(j + 1) / (NOUT - 1);
        float ftop = fmaxf(fo[j], fo[j + 1]);
        if (ftop < lo + 1e-3f)
            continue;
        int ks = (int)floorf((sa_ + sb_) / 2 - st->s0);
        for (int k = k0; k < k1; k++) {
            float ya = fmaxf(lo, (float)k * STEP), yb = fminf(ftop, (float)(k + 1) * STEP);
            if (yb - ya < 1e-4f)
                continue;
            poly_set rest, next;
            rest.n = 1, rest.m[0] = 4;
            float quad[4][2] = {{sa_, ya}, {sb_, ya}, {sb_, yb}, {sa_, yb}};
            memcpy(rest.p[0], quad, sizeof quad);
            if (ks >= 0 && ks < st->n)
                for (int q = st->start[ks]; q < st->start[ks + 1] && rest.n; q++) {
                    int t = st->idx[q];
                    if ((c->hid && c->hid[t]) || fabsf(P(c, t, 0)[axis] - plane) > EPS_PLANE || fabsf(P(c, t, 1)[axis] - plane) > EPS_PLANE ||
                        fabsf(P(c, t, 2)[axis] - plane) > EPS_PLANE)
                        continue;
                    float tri[3][2], tlo = 1e30f, thi = -1e30f, ylo = 1e30f, yhi = -1e30f;
                    for (int v = 0; v < 3; v++) {
                        tri[v][0] = P(c, t, v)[sa], tri[v][1] = P(c, t, v)[1];
                        tlo = fminf(tlo, tri[v][0]), thi = fmaxf(thi, tri[v][0]);
                        ylo = fminf(ylo, tri[v][1]), yhi = fmaxf(yhi, tri[v][1]);
                    }
                    if (thi <= sa_ + 1e-5f || tlo >= sb_ - 1e-5f || yhi <= ya + 1e-5f || ylo >= yb - 1e-5f)
                        continue;
                    if (fabsf(poly_area((const float (*)[2])tri, 3)) < 1e-6f)
                        continue;
                    next.n = 0;
                    for (int r = 0; r < rest.n; r++)
                        subtract((const float (*)[2])rest.p[r], rest.m[r], (const float (*)[2])tri, 3, &next);
                    rest = next;
                }
            for (int r = 0; r < rest.n; r++)
                if (fabsf(poly_area((const float (*)[2])rest.p[r], rest.m[r])) > 1e-5f)
                    emit_front_piece(c, axis, plane, (const float (*)[2])rest.p[r], rest.m[r], lo, hi);
        }
    }
}

static int build_fronts(ctx *c)
{
    if (!(T34_MODE & 16384) || !c->floats || !c->ffoot[0])
        return 0;
    const grid *g = &c->tops;
    for (int cz = 0; cz < g->d; cz++)
        for (int cx = 0; cx < g->w; cx++) {
            int i = cz * g->w + cx;
            for (int dir = 0; dir < 2; dir++) {
                if (c->ulo[dir] && c->ulo[dir][i] == c->ulo[dir][i]) {
                    /* round 5's upper band: whole steps from the lower neighbour's top up to the outline */
                    const float *uf = &c->ufoot[dir][NOUT * i];
                    float ulo = c->ulo[dir][i], uhi = -1e30f;
                    for (int k = 0; k < NOUT; k++)
                        uhi = fmaxf(uhi, uf[k]);
                    int axis = dir ? 2 : 0;
                    float plane = axis ? g->z0 + (float)cz + 1 : g->x0 + (float)cx + 1;
                    float s0 = axis ? g->x0 + (float)cx : g->z0 + (float)cz;
                    int k0 = (int)floorf(ulo / STEP + 1e-3f), k1 = (int)ceilf(uhi / STEP - 1e-3f);
                    c->t34_fronts++, c->t34_front_area += uhi - ulo;
                    for (int jj = 0; jj + 1 < NOUT; jj++) {
                        float sa_ = s0 + (float)jj / (NOUT - 1), sb_ = s0 + (float)(jj + 1) / (NOUT - 1);
                        if (fmaxf(uf[jj], uf[jj + 1]) < ulo + 1e-3f)
                            continue;
                        float quad[4][2] = {{sa_, ulo}, {sb_, ulo}, {sb_, uf[jj + 1]}, {sa_, uf[jj]}}, a[8][2], b2[8][2], r[8][2];
                        int m = clip_y((const float (*)[2])quad, 4, ulo, 1, a);
                        for (int k = k0; k < k1 && m >= 3; k++) {
                            int q = clip_y((const float (*)[2])a, m, (float)k * STEP, 1, b2);
                            q = clip_y((const float (*)[2])b2, q, (float)(k + 1) * STEP, 0, r);
                            if (q >= 3 && fabsf(poly_area((const float (*)[2])r, q)) > 1e-5f)
                                emit_front_piece(c, axis, plane, (const float (*)[2])r, q, -1e30f, uhi);
                        }
                    }
                }
                const float *fo = &c->ffoot[dir][NOUT * i];
                float lo = c->bot[i], hi = -1e30f;
                for (int k = 0; k < NOUT; k++)
                    hi = fmaxf(hi, fo[k]);
                if (fo[0] != fo[0] || lo != lo || hi < lo + MIN_DROP)
                    continue;
                int axis = dir ? 2 : 0;
                float plane = axis ? g->z0 + (float)cz + 1 : g->x0 + (float)cx + 1;
                float s0 = axis ? g->x0 + (float)cx : g->z0 + (float)cz;
                c->t34_fronts++, c->t34_front_area += hi - lo;
                /* Between the block's underside and the outline, cut at whole
                 * steps; ends of the cell exact (the outline's end points sit a
                 * thousandth inside). */
                int k0 = (int)floorf(lo / STEP + 1e-3f), k1 = (int)ceilf(hi / STEP - 1e-3f);
                float fmin = 1e30f;
                for (int k = 0; k < NOUT; k++)
                    fmin = fminf(fmin, fo[k]);
                /* The game's side ends in a point (a foot cut on the diagonal)
                 * that reaches the block's underside: the rock's own tip. Filled
                 * under, it hung as a lone flag; left open, it reads as a point. */
                c->front_wedge = !(T34_MODE & 65536) && hi - fmin > STEP / 4 && fmin - lo < STEP / 4;
                if (c->front_wedge) {
                    c->t34_tips++;
                    continue;
                }
                if (r8_mode(c) & 2) {
                    r8_front_exact(c, axis, plane, s0, fo, lo, hi);
                    goto backing;
                }
                for (int j = 0; j + 1 < NOUT; j++) {
                    float sa_ = s0 + (float)j / (NOUT - 1), sb_ = s0 + (float)(j + 1) / (NOUT - 1);
                    if (fmaxf(fo[j], fo[j + 1]) < lo + 1e-3f)
                        continue;
                    float quad[4][2] = {{sa_, lo}, {sb_, lo}, {sb_, fo[j + 1]}, {sa_, fo[j]}}, a[8][2], b2[8][2], r[8][2];
                    int m = clip_y((const float (*)[2])quad, 4, lo, 1, a);
                    for (int k = k0; k < k1 && m >= 3; k++) {
                        int q = clip_y((const float (*)[2])a, m, (float)k * STEP, 1, b2);
                        q = clip_y((const float (*)[2])b2, q, (float)(k + 1) * STEP, 0, r);
                        if (q >= 3 && fabsf(poly_area((const float (*)[2])r, q)) > 1e-5f)
                            emit_front_piece(c, axis, plane, (const float (*)[2])r, q, lo, hi);
                    }
                }
            backing:;
                float bt = c->fback[dir][i], y0 = fmaxf(lo, fmin);
                if (bt == bt && bt > y0 + MIN_DROP) {
                    c->t34_backs++;
                    for (int k = (int)floorf(y0 / STEP + 1e-3f); (float)k * STEP < bt - 1e-3f; k++) {
                        float ya = fmaxf(y0, (float)k * STEP), yb = fminf(bt, (float)(k + 1) * STEP);
                        if (yb - ya < 1e-3f)
                            continue;
                        float quad[4][2] = {{s0, ya}, {s0 + 1, ya}, {s0 + 1, yb}, {s0, yb}};
                        emit_front_piece(c, axis, plane - BACK_IN, (const float (*)[2])quad, 4, -1e30f, bt);
                    }
                }
            }
        }
    return c->oom ? -1 : 0;
}

/* ---- round 7: backings ----
 *
 * Small patches of sky showed through the walls when turned: through the
 * see-through texels of the game's tiles (an arch window, the rock points of a
 * fringe row) where the block behind them had no face, and through slots the
 * front faces left between a sloping foot and the side above. Every block now
 * has a backing a hundredth inside each of its open sides, from its underside
 * to its top wherever no neighbouring block stands against it. Faces in front
 * of it hide it; it shows only where the wall in front lets the sky through.
 * Drawn on turned views only (a +a backing is a front face to front0.py; a -a
 * one faces away from the 0 degree camera). Its texture: the nearest solid tile
 * of the game's sides on that plane. */
/* Round 7: is the tile of triangle t (and its partner) opaque all over, out to its
 * edges (holey_tile samples inside only: a notched edge passes it)? */
static int find_opaque(const ctx *c, int t);
static int tri_opaque(const ctx *c, int t)
{
    if (!c->opaque)
        return find_opaque(c, t);
    if (c->opaque[t] == 2)
        c->opaque[t] = (signed char)find_opaque(c, t);
    return c->opaque[t];
}
static int find_opaque(const ctx *c, int t)
{
    const hs_vertex *vv = &c->v[3 * t];
    for (int a = 0; a <= 32; a++)
        for (int b = 0; a + b <= 32; b++) {
            float wa = (0.02f + (float)a) / 32.06f, wb = (0.02f + (float)b) / 32.06f, wc = 1 - wa - wb;
            float tu = wa * vv[0].uv[0] + wb * vv[1].uv[0] + wc * vv[2].uv[0];
            float tv = wa * vv[0].uv[1] + wb * vv[1].uv[1] + wc * vv[2].uv[1];
            int ux = (int)floorf(tu * 2048), vy = (int)floorf(tv * 1024);
            ux = ux < 0 ? 0 : ux > 2047 ? 2047 : ux, vy = vy < 0 ? 0 : vy > 1023 ? 1023 : vy;
            if (c->alpha[(size_t)vy * 2048 + (size_t)ux] < 128)
                return 0;
        }
    return 1;
}
static int tile_opaque(const ctx *c, int axis, int t)
{
    if (!c->alpha)
        return 1;
    int u = tile_partner(c, axis, t);
    return tri_opaque(c, t) && (u < 0 || tri_opaque(c, u));
}
/* ... the nearest such tile along the axis to tile t (as solid_tile, stricter), -1 if none. */
static int opaque_tile(const ctx *c, int axis, int t)
{
    int sa = axis == 0 ? 2 : 0;
    float s = 0, w[3], pa = P(c, t, 0)[axis];
    for (int i = 0; i < 3; i++)
        s += P(c, t, i)[sa] / 3;
    for (int guard = 0, u = t; guard < 64 && u >= 0; guard++) {
        float box[4];
        tile_box(c, axis, u, box);
        u = side_at(c, axis, +1, s, box[3] + STEP / 2, 0, pa, w);
        if (u >= 0 && !c->tile[u].cut && !c->tile[u].roof && tile_opaque(c, axis, u))
            return u;
    }
    const strip *st = &c->side[axis ? 1 : 0][0];
    int best = -1;
    float best_score = 1e30f;
    for (int ring = 0; ring <= MATCH_RING && ring < st->n; ring++)
        for (int dir = -1; dir <= 1; dir += 2) {
            int k = (int)floorf(s - st->s0) + dir * ring;
            if (k < 0 || k >= st->n || (ring == 0 && dir > 0))
                continue;
            for (int i = st->start[k]; i < st->start[k + 1]; i++) {
                int u = st->idx[i];
                if (c->tile[u].cut || c->tile[u].roof || !c->tile[u].full || !tile_opaque(c, axis, u))
                    continue;
                float cs = 0;
                for (int j = 0; j < 3; j++)
                    cs += P(c, u, j)[sa] / 3;
                float score = (cs - s) * (cs - s) + fabsf(P(c, u, 0)[axis] - pa) * 0.01f;
                if (score < best_score)
                    best_score = score, best = u;
            }
        }
    return best;
}

static void emit_back(ctx *c, int axis, int sign, float plane, const float (*poly)[2], int n)
{
    if (c->flags & HS_RECORD_TILES) /* the base's faces are edited by hand in ticket 48, not tile by tile */
        memset(&c->cur_show, 0, sizeof c->cur_show);
    if (r6_offax_piece(c, axis, sign, plane, poly, n))
        return; /* none in a pit (round 6): the crater's own rock is its wall */
    float cs = 0, cy = 0;
    for (int i = 0; i < n; i++)
        cs += poly[i][0] / (float)n, cy += poly[i][1] / (float)n;
    int src = nearest_side(c, axis, plane, cs, cy);
    if (src < 0)
        return;
    if (c->tile[src].cut || holey_tile(c, axis, src)) {
        int alt = solid_tile(c, axis, src);
        if (alt >= 0)
            src = alt;
    }
    /* a backing is opaque out to its edges: a tile notched at an edge (holey_tile looks
       inside only) would leave the notch open behind the same notch in front */
    if (!(T34_MODE & 1073741824) && !tile_opaque(c, axis, src)) {
        int alt = opaque_tile(c, axis, src);
        if (alt >= 0)
            src = alt, c->r7_opaque++;
    }
    float off_s, off_y;
    lay_over(c, axis, src, cs, cy, &off_s, &off_y);
    float centre[2] = {floorf(cs + off_s) + 0.5f, (floorf((cy + off_y) / STEP) + 0.5f) * STEP};
    poly_set got;
    c->face_sign = (float)sign;
    int before = c->on;
    emit_from(c, axis, plane, poly, n, P(c, src, 0)[axis], off_s, off_y, centre, 0, &got);
    c->face_sign = -1;
    c->r7_back_tris += (c->on - before) / 3;
}

/* What faces stand on a cell edge's plane (the game's, kept on a turned view, and
 * the new ones so far), bucketed by axis, facing, plane and whole s: a backing
 * goes only behind them. Where the game rounds a corner or sets a wall back
 * there is no face on the edge, and a backing there would stand in the open. */
typedef struct {
    int key, s, tri; /* key: plane * 4 + axis/2 * 2 + (facing +) ; tri: game triangle, or -1 - new one */
} pl_ent;
static pl_ent *pl_e;
static int pl_n;
static int pl_cmp(const void *a, const void *b)
{
    const pl_ent *x = a, *y = b;
    return x->key != y->key ? (x->key < y->key ? -1 : 1) : x->s != y->s ? (x->s < y->s ? -1 : 1) : 0;
}
static const float *pl_pos(const ctx *c, int tri, int j) { return tri >= 0 ? P(c, tri, j) : c->ov[3 * (-1 - tri) + j].pos; }
static void pl_add(ctx *c, int tri, const float *nrm, int *cap)
{
    int axis = fabsf(nrm[0]) >= SIDE_MIN ? 0 : fabsf(nrm[2]) >= SIDE_MIN ? 2 : -1;
    if (axis < 0)
        return;
    float a = pl_pos(c, tri, 0)[axis], r = roundf(a);
    if (fabsf(a - r) > 2e-3f || fabsf(pl_pos(c, tri, 1)[axis] - a) > 2e-3f || fabsf(pl_pos(c, tri, 2)[axis] - a) > 2e-3f)
        return;
    int sa = axis == 0 ? 2 : 0;
    float lo = 1e30f, hi = -1e30f;
    for (int j = 0; j < 3; j++)
        lo = fminf(lo, pl_pos(c, tri, j)[sa]), hi = fmaxf(hi, pl_pos(c, tri, j)[sa]);
    for (int k = (int)floorf(lo); (float)k < hi - 1e-4f; k++) {
        if (pl_n == *cap) {
            int nc = *cap ? 2 * *cap : 4096;
            pl_ent *e = realloc(pl_e, sizeof *e * (size_t)nc);
            if (!e)
                return;
            pl_e = e, *cap = nc;
        }
        pl_e[pl_n].key = (int)r * 4 + (axis / 2) * 2 + (nrm[axis] > 0);
        pl_e[pl_n].s = k, pl_e[pl_n].tri = tri, pl_n++;
    }
}
static void pl_build(ctx *c)
{
    int cap = 0;
    free(pl_e), pl_e = NULL, pl_n = 0;
    for (int t = 0; t < c->tris; t++)
        if (!(c->hid && c->hid[t]))
            pl_add(c, t, N(c, t), &cap);
    for (int i = 0; i < c->on / 3; i++)
        pl_add(c, -1 - i, c->ov[3 * i].nrm, &cap);
    qsort(pl_e, (size_t)pl_n, sizeof *pl_e, pl_cmp);
}
static int pl_covered(const ctx *c, int axis, int sign, float edge, float s, float y)
{
    pl_ent k = {(int)roundf(edge) * 4 + (axis / 2) * 2 + (sign > 0), (int)floorf(s), 0};
    int lo = 0, hi = pl_n;
    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (pl_cmp(&pl_e[m], &k) < 0)
            lo = m + 1;
        else
            hi = m;
    }
    int sa = axis == 0 ? 2 : 0;
    for (int i = lo; i < pl_n && pl_e[i].key == k.key && pl_e[i].s == k.s; i++) {
        int t = pl_e[i].tri;
        float a[2] = {pl_pos(c, t, 0)[sa], pl_pos(c, t, 0)[1]}, b[2] = {pl_pos(c, t, 1)[sa], pl_pos(c, t, 1)[1]},
              d[2] = {pl_pos(c, t, 2)[sa], pl_pos(c, t, 2)[1]}, q[2] = {s, y}, w[3];
        if (bary(a, b, d, q, w) && w[0] >= -1e-4f && w[1] >= -1e-4f && w[2] >= -1e-4f)
            return 1;
    }
    return 0;
}

/* All the triangles (the game's kept on a turned view, the new ones so far), by
 * the cells their footprint overlaps: is anything set back behind an edge? */
static int *cg_start, *cg_idx;
/* Per entry of cg_idx: the triangle's bounds (lo, hi per coordinate), and whether
 * cg_hit skips it whatever the ray (a top, or no area). Only a speed-up: a ray
 * that misses the bounds misses the triangle. */
typedef struct {
    float lo[3], hi[3];
    int skip;
} cg_ent;
static cg_ent *cg_info;
static void cg_build(ctx *c)
{
    const grid *g = &c->tops;
    int nc = g->w * g->d, tot = c->tris + c->on / 3;
    free(cg_start), free(cg_idx);
    cg_start = calloc((size_t)nc + 1, sizeof(int)), cg_idx = NULL;
    if (!cg_start)
        return;
    for (int pass = 0; pass < 2; pass++) {
        int *fill = pass ? calloc((size_t)nc, sizeof(int)) : NULL;
        if (pass && !fill)
            return;
        for (int u = 0; u < tot; u++) {
            int tri = u < c->tris ? u : -1 - (u - c->tris);
            if (tri >= 0 && c->hid && c->hid[tri])
                continue;
            float x0 = 1e30f, x1 = -1e30f, z0 = 1e30f, z1 = -1e30f;
            for (int j = 0; j < 3; j++) {
                const float *q = pl_pos(c, tri, j);
                x0 = fminf(x0, q[0]), x1 = fmaxf(x1, q[0]), z0 = fminf(z0, q[2]), z1 = fmaxf(z1, q[2]);
            }
            int ax = (int)floorf(x0 - g->x0 - 1e-3f), bx = (int)floorf(x1 - g->x0 + 1e-3f);
            int az = (int)floorf(z0 - g->z0 - 1e-3f), bz = (int)floorf(z1 - g->z0 + 1e-3f);
            for (int z = az < 0 ? 0 : az; z <= bz && z < g->d; z++)
                for (int x = ax < 0 ? 0 : ax; x <= bx && x < g->w; x++) {
                    int cell = z * g->w + x;
                    if (!pass)
                        cg_start[cell + 1]++;
                    else
                        cg_idx[cg_start[cell] + fill[cell]++] = tri;
                }
        }
        if (!pass) {
            for (int i = 0; i < nc; i++)
                cg_start[i + 1] += cg_start[i];
            cg_idx = malloc(sizeof(int) * (size_t)(cg_start[nc] + 1));
            free(cg_info), cg_info = malloc(sizeof *cg_info * (size_t)(cg_start[nc] + 1));
            if (!cg_idx || !cg_info) {
                free(cg_idx), cg_idx = NULL;
                return;
            }
        }
        free(fill);
    }
    for (int k = 0; k < cg_start[nc]; k++) {
        int t = cg_idx[k];
        const float *a = pl_pos(c, t, 0), *b = pl_pos(c, t, 1), *e = pl_pos(c, t, 2);
        cg_ent *f = &cg_info[k];
        for (int i = 0; i < 3; i++)
            f->lo[i] = fminf(a[i], fminf(b[i], e[i])), f->hi[i] = fmaxf(a[i], fmaxf(b[i], e[i]));
        float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {e[0] - a[0], e[1] - a[1], e[2] - a[2]};
        float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        f->skip = nl < 1e-9f || fabsf(n[1]) / nl > 0.7f;
    }
}
/* Where along the segment p0-p1 (0..1) it first crosses a side triangle (not a top, not
 * one on the edge plane or just inside it); -1 if it crosses none. */
static float cg_hit(const ctx *c, int cell, const float *p0, const float *p1, int axis, float edge)
{
    float best = -1;
    if (!cg_idx)
        return best;
    float d[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]}, lo[3], hi[3];
    for (int i = 0; i < 3; i++)
        lo[i] = fminf(p0[i], p1[i]) - 1e-3f, hi[i] = fmaxf(p0[i], p1[i]) + 1e-3f;
    for (int k = cg_start[cell]; k < cg_start[cell + 1]; k++) {
        const cg_ent *f = &cg_info[k];
        if (f->skip || f->lo[0] > hi[0] || f->hi[0] < lo[0] || f->lo[1] > hi[1] || f->hi[1] < lo[1] ||
            f->lo[2] > hi[2] || f->hi[2] < lo[2])
            continue;
        int t = cg_idx[k];
        const float *a = pl_pos(c, t, 0), *b = pl_pos(c, t, 1), *e = pl_pos(c, t, 2);
        if (fabsf(a[axis] - edge) < 0.025f && fabsf(b[axis] - edge) < 0.025f && fabsf(e[axis] - edge) < 0.025f)
            continue; /* on the edge, or a backing a hundredth inside it */
        float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {e[0] - a[0], e[1] - a[1], e[2] - a[2]};
        float pv[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
        float det = e1[0] * pv[0] + e1[1] * pv[1] + e1[2] * pv[2];
        if (fabsf(det) < 1e-9f)
            continue;
        float inv = 1 / det, tv[3] = {p0[0] - a[0], p0[1] - a[1], p0[2] - a[2]};
        float u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) * inv;
        if (u < 0 || u > 1)
            continue;
        float qv[3] = {tv[1] * e1[2] - tv[2] * e1[1], tv[2] * e1[0] - tv[0] * e1[2], tv[0] * e1[1] - tv[1] * e1[0]};
        float v = (d[0] * qv[0] + d[1] * qv[1] + d[2] * qv[2]) * inv;
        if (v < 0 || u + v > 1)
            continue;
        float tt = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) * inv;
        if (tt >= 0 && tt <= 1 && (best < 0 || tt < best))
            best = tt;
    }
    return best;
}

/* Is the foot of a side over something on screen? For each turned view that
 * sees the side: nothing stands in front of the foot (the line of sight through
 * a point half a step above it, toward the camera, passes inside no block), and
 * the line of sight through a point just under the foot passes inside some
 * block (in front of it or behind it). If so the sky between the game's rock
 * points there is a hole in the picture (the user's gaps at a foot, round 7);
 * if not the foot is on the island's outline, or hidden behind another wall's
 * (whose rock points would show this backing), and the rock points are the
 * outline's jagged edge, left as they are. */
/* Does the line of sight p0 + t fw, t in [t0, t1], pass inside a block? With
 * from_air, only a block it enters from the air (through a face that is drawn:
 * the line starts inside the island, and leaves it through its underside or
 * passes from block to block with no face between). */
static int sight_in_block(const ctx *c, const float *p0, const float *fw, float t0, float t1, int from_air)
{
    const grid *g = &c->tops;
    int air = !from_air;
    for (float t = t0; t <= t1; t += 0.05f) {
        float p[3] = {p0[0] + fw[0] * t, p0[1] + fw[1] * t, p0[2] + fw[2] * t}, top;
        int cx = (int)floorf(p[0] - g->x0), cz = (int)floorf(p[2] - g->z0), in = 0;
        if (cx >= 0 && cz >= 0 && cx < g->w && cz < g->d) {
            float b = c->bot[cz * g->w + cx];
            in = b == b && p[1] > b + 1e-3f && top_at(c, p[0], p[2], &top) && p[1] < top - 1e-3f;
        }
        if (in && air)
            return 1;
        if (!in)
            air = 1;
    }
    return 0;
}
/* ... and is it the sky that the rock points let through there (the line of
 * sight through them, past the block, passes inside no other block)? Where
 * another wall shows through them they are left as they are. */
static int plane_solid(const ctx *c, int axis, int sign, float edge, float ss, float yy, int only_new);
static int foot_over_something(const ctx *c, int axis, int sign, float edge, float s, float y, float ymid)
{
    static const float fw[3][3] = {{-0.612f, -0.5f, 0.612f}, {0.612f, -0.5f, 0.612f}, {0.612f, -0.5f, -0.612f}}; /* 90, 180, 270 */
    for (int k = 0; k < 3; k++) {
        if (-fw[k][axis] * (float)sign <= 0)
            continue; /* the side faces away at that angle */
        float p0[3], p1[3], p2[3];
        p0[axis] = p1[axis] = edge + (float)sign * 0.01f, p0[axis == 0 ? 2 : 0] = p1[axis == 0 ? 2 : 0] = s;
        p0[1] = y, p1[1] = y + 0.05f + STEP / 2;
        p2[axis] = edge - (float)sign * 0.01f, p2[axis == 0 ? 2 : 0] = s, p2[1] = ymid;
        if (!sight_in_block(c, p1, fw[k], -60, 0, 0) && sight_in_block(c, p0, fw[k], -60, 60, 0) &&
            !sight_in_block(c, p2, fw[k], 0, 60, 1))
            return 1;
    }
    return 0;
}

/* How much of the cell its top covers (in plan, the top level only). */
static float top_cover(const ctx *c, int cx, int cz)
{
    const grid *g = &c->tops;
    int i = cz * g->w + cx;
    float area = 0;
    for (int k = g->start[i]; k < g->start[i + 1]; k++) {
        int t = g->idx[k];
        if ((c->hid && c->hid[t]) || N(c, t)[1] < 0.7f)
            continue;
        float mx = 0, mz = 0, my = 0, top;
        for (int j = 0; j < 3; j++)
            mx += P(c, t, j)[0] / 3, mz += P(c, t, j)[2] / 3, my += P(c, t, j)[1] / 3;
        if ((int)floorf(mx - g->x0) != cx || (int)floorf(mz - g->z0) != cz || (top_at(c, mx, mz, &top) && my < top - 1e-3f))
            continue;
        area += 0.5f * fabsf((P(c, t, 1)[0] - P(c, t, 0)[0]) * (P(c, t, 2)[2] - P(c, t, 0)[2]) - (P(c, t, 2)[0] - P(c, t, 0)[0]) * (P(c, t, 1)[2] - P(c, t, 0)[2]));
    }
    return area;
}

#define SETBACK_MAX 0.98f
#define MAX_LEDGES 4096
static float ledge[MAX_LEDGES][3]; /* cell, height: where a set-back wall stands on a ledge; 1 if the course
                                     under it has faces on the edge all along (square) */
static int nledge;
/* Ticket 70: on a staircase map, the side (cell, d as below) and the row k each backing was laid on, by its
   faces t0 .. t1, so that the backings of the walls ticket 63's rounds take away go with them and are laid
   again behind what stands there then (r70_take, build_backs_in). */
typedef struct {
    int t0, t1, cell, d, k;
} r70_back;
static r70_back *r70_backs;
static int r70_n, r70_cap;
typedef struct {
    int cell, d, k; /* k < 0 in a search: any row */
} r70_spot;
static int r70_has(const r70_spot *s, int n, int cell, int d, int k)
{
    for (int j = 0; j < n; j++)
        if (s[j].cell == cell && s[j].d == d && (k < 0 || s[j].k == k))
            return 1;
    return 0;
}
static void r70_note(const ctx *c, int t0, int cell, int d, int k)
{
    if (!c->stair || c->on / 3 == t0)
        return;
    if (r70_n == r70_cap) {
        int cap = r70_cap ? 2 * r70_cap : 256;
        r70_back *nb = realloc(r70_backs, sizeof *nb * (size_t)cap);
        if (!nb)
            return;
        r70_backs = nb, r70_cap = cap;
    }
    r70_backs[r70_n++] = (r70_back){t0, c->on / 3, cell, d, k};
}
/* The backings, on every side and row of a floating map's blocks; with only, on those sides and rows alone
   (ticket 70). */
static int build_backs_in(ctx *c, const r70_spot *only, int nonly);
static int build_backs(ctx *c)
{
    free(r70_backs), r70_backs = NULL, r70_n = r70_cap = 0;
    return build_backs_in(c, NULL, 0);
}
static int build_backs_in(ctx *c, const r70_spot *only, int nonly)
{
    nledge = 0;
    if (!(T34_MODE & 8388608) || !c->floats || !c->bot)
        return 0;
    const grid *g = &c->tops;
    pl_build(c);
    cg_build(c);
    for (int cz = 0; cz < g->d && !c->oom; cz++)
        for (int cx = 0; cx < g->w && !c->oom; cx++) {
            int i = cz * g->w + cx;
            float ti, bi = c->bot[i];
            if (bi != bi || !top_at(c, g->x0 + (float)cx + 0.5f, g->z0 + (float)cz + 0.5f, &ti) || ti < bi + MIN_DROP)
                continue;
            /* a cell its top covers only in part (a low wall, a post on the cell's floor): backed only
               behind the faces it has, not closed as a block */
            int partial = top_cover(c, cx, cz) < 0.98f;
            for (int d = 0; d < 4; d++) {
                if (only && !r70_has(only, nonly, i, d, -1))
                    continue;
                int axis = d < 2 ? 0 : 2, sign = (d & 1) ? -1 : 1;
                int x = cx + (axis == 0 ? sign : 0), z = cz + (axis == 2 ? sign : 0);
                float tj = NAN, bj = NAN;
                if (x >= 0 && z >= 0 && x < g->w && z < g->d) {
                    int j = z * g->w + x;
                    float y;
                    if (c->bot[j] == c->bot[j] && top_at(c, g->x0 + (float)x + 0.5f, g->z0 + (float)z + 0.5f, &y))
                        tj = y, bj = c->bot[j];
                }
                /* the open spans of the side: [bi, ti] less the neighbour's block; and the
                   span the neighbour closes (shut[]), backed only where the neighbour's own
                   wall is set back from the edge (a rounded tower) */
                float span[3][2];
                int ns = 0, shut[3] = {0, 0, 0};
                if (tj != tj)
                    span[ns][0] = bi, span[ns][1] = ti, ns++;
                else {
                    if (tj < ti - MIN_DROP)
                        span[ns][0] = fmaxf(bi, tj), span[ns][1] = ti, ns++;
                    if (bj > bi + MIN_DROP)
                        span[ns][0] = bi, span[ns][1] = fminf(ti, bj), ns++;
                    if (fminf(ti, tj) > fmaxf(bi, bj) + MIN_DROP && !(T34_MODE & 67108864))
                        span[ns][0] = fmaxf(bi, bj), span[ns][1] = fminf(ti, tj), shut[ns] = 1, ns++;
                }
                float edge = axis == 0 ? g->x0 + (float)cx + (sign > 0 ? 1 : 0) : g->z0 + (float)cz + (sign > 0 ? 1 : 0);
                float s0 = axis == 0 ? g->z0 + (float)cz : g->x0 + (float)cx;
                for (int q = 0; q < ns; q++) {
                    if (span[q][1] < span[q][0] + MIN_DROP)
                        continue;
                    float prev_dep[8] = {0, 0, 0, 0, 0, 0, 0, 0};
                    if (!shut[q])
                        c->r7_backs++;
                    for (int k = (int)floorf(span[q][0] / STEP + 1e-3f); (float)k * STEP < span[q][1] - 1e-3f; k++) {
                        float ya = fmaxf(span[q][0], (float)k * STEP), yb = fminf(span[q][1], (float)(k + 1) * STEP);
                        if (yb - ya < 1e-3f)
                            continue;
                        /* ticket 70: laid again on these rows alone; the others are read for prev_dep */
                        int want = !only || r70_has(only, nonly, i, d, k);
                        /* the rock points (the cut-out rows at a column's foot) stay open where the
                           foot is on the island's outline: its jagged edge */
                        /* ... unless a new piece closes the whole side under them: a band a quarter of a
                           step deep straight under the row, opaque across the cell's whole width, of faces
                           this generator drew (round 6's filled foot, bg111_08 at 90). Sky the game's rock
                           points let through above it is a hole, framed on every side, not the outline.
                           The game's own rock points do not count, nor a band open anywhere along the side
                           (a sawtooth of new strips): the outline stays as it was */
                        int cutrow = 0;
                        /* ticket 59: on a staircase map only the lowest row (the rock points); a row above it of
                           the game's fringe, left open, showed the sky through the block (bg111_02 8,19 with a third
                           row open; bg111_11 8,1 with the second, once the column behind it was cut) */
                        if (ya < bi + (float)(c->stair ? 1 : CUT_ROWS) * STEP - 1e-3f && !(T34_MODE & 268435456) && !(r8_mode(c) & 16)) { /* round 8: the base is flat, the game's rock points are inside the side */
                            int over = 0;
                            for (int e8 = 0; e8 < 8 && !over && !c->stair; e8++)
                                over = foot_over_something(c, axis, sign, edge, s0 + ((float)e8 + 0.5f) / 8, bi - 0.05f, (ya + yb) / 2);
                            /* ticket 59: on a staircase map open wherever the foot is on the outline: closed only
                               where a block beside the cell spans the row, as the sight through the points would
                               go on into it (a hole in the wall, bg111_01 12,1 at 180), not by far blocks */
                            for (int dz8 = -1; dz8 <= 1 && c->stair && !over; dz8++)
                                for (int dx8 = -1; dx8 <= 1 && !over; dx8++) {
                                    int x8 = cx + dx8, z8 = cz + dz8;
                                    float t8;
                                    if ((!dx8 && !dz8) || x8 < 0 || z8 < 0 || x8 >= g->w || z8 >= g->d)
                                        continue;
                                    int j8 = z8 * g->w + x8;
                                    over = c->bot[j8] == c->bot[j8] && c->bot[j8] <= ya + 1e-3f &&
                                           top_at(c, g->x0 + (float)x8 + 0.5f, g->z0 + (float)z8 + 0.5f, &t8) && t8 >= yb - 1e-3f;
                                }
                            if (!over) {
                                int shut = c->alpha && !(T34_MODE & 536870912) && ya > bi + 0.3f * STEP;
                                for (int a16 = 0; a16 < 16 && shut; a16++)
                                    for (int b3 = 0; b3 < 3 && shut; b3++)
                                        shut = plane_solid(c, axis, sign, edge, s0 + ((float)a16 + 0.5f) / 16, ya - (0.02f + 0.1f * (float)b3) * STEP, 1);
                                if (!shut)
                                    continue;
                                c->r7_closed++;
                                cutrow = 1;
                            }
                        }
                        /* past each end by two hundredths where the next cell along the side has a block
                           over the whole span (a concave corner: the ray through the game's last column
                           of texels there would pass beside the backing's end) */
                        float lo = s0, hi = s0 + 1;
                        for (int e = -1; e <= 1; e += 2) {
                            int ex = cx + (axis == 0 ? 0 : e), ez = cz + (axis == 0 ? e : 0);
                            float te;
                            if (ex < 0 || ez < 0 || ex >= g->w || ez >= g->d)
                                continue;
                            int j = ez * g->w + ex;
                            if (c->bot[j] == c->bot[j] && c->bot[j] <= ya + 1e-3f &&
                                top_at(c, g->x0 + (float)ex + 0.5f, g->z0 + (float)ez + 0.5f, &te) && te >= yb - 1e-3f) {
                                if (e < 0)
                                    lo -= 2 * BACK_IN;
                                else
                                    hi += 2 * BACK_IN;
                            }
                        }
                        /* by eighths of the cell, each sampled at nine points: a hundredth behind
                           the faces on the edge, or, where the game rounds a corner or sets a wall
                           back (no face on the edge, one behind it in the cell), a hundredth behind
                           the deepest of those; where the side is open (none), behind the edge */
                        float dep[8];
                        for (int e8 = 0; e8 < 8; e8++) {
                            int on = 1;
                            float deep = 0;
                            for (int a3 = 0; a3 < 3; a3++)
                                for (int b3 = 0; b3 < 3; b3++) {
                                    float ss = s0 + ((float)e8 + 0.1f + 0.4f * (float)a3) / 8, yy = ya + (yb - ya) * (0.1f + 0.4f * (float)b3);
                                    if (on && !pl_covered(c, axis, sign, edge, ss, yy))
                                        on = 0;
                                    float p0[3], p1[3];
                                    p0[axis] = edge - (float)sign * 2e-3f, p1[axis] = edge - (float)sign * SETBACK_MAX;
                                    p0[axis == 0 ? 2 : 0] = p1[axis == 0 ? 2 : 0] = ss, p0[1] = p1[1] = yy;
                                    float h = cg_hit(c, i, p0, p1, axis, edge);
                                    if (h >= 0)
                                        deep = fmaxf(deep, 2e-3f + h * (SETBACK_MAX - 2e-3f));
                                }
                            dep[e8] = on || (T34_MODE & 67108864) ? 0 : partial ? -1 : deep;
                            { /* none where the cell's top just inside the edge is lower than the piece (a
                                 low wall or a post standing on the floor of the cell: the air round it) */
                                float q[3], lt;
                                q[axis] = edge - (float)sign * 0.05f, q[axis == 0 ? 2 : 0] = s0 + ((float)e8 + 0.5f) / 8, q[1] = 0;
                                if (!top_at(c, q[0], q[2], &lt) || lt < yb - 1e-3f)
                                    dep[e8] = -1;
                            }
                            if (shut[q]) { /* the neighbour's wall: on the edge, or set back in its cell? */
                                int jn = z * g->w + x, setb = 0, onj = 1;
                                for (int a3 = 0; a3 < 3; a3++)
                                    for (int b3 = 0; b3 < 3; b3++) {
                                        float ss = s0 + ((float)e8 + 0.1f + 0.4f * (float)a3) / 8, yy = ya + (yb - ya) * (0.1f + 0.4f * (float)b3);
                                        if (onj && !pl_covered(c, axis, -sign, edge, ss, yy))
                                            onj = 0;
                                        float p0[3], p1[3];
                                        p0[axis] = edge + (float)sign * 2e-3f, p1[axis] = edge + (float)sign * SETBACK_MAX;
                                        p0[axis == 0 ? 2 : 0] = p1[axis == 0 ? 2 : 0] = ss, p0[1] = p1[1] = yy;
                                        float h = cg_hit(c, jn, p0, p1, axis, edge);
                                        if (h >= 0 && 2e-3f + h * (SETBACK_MAX - 2e-3f) > 0.02f)
                                            setb = 1;
                                    }
                                if (onj || !setb)
                                    dep[e8] = -1; /* none here */
                            }
                        }
                        (void)cutrow;
                        /* a ledge where a set-back run starts above a step backed at the edge */
                        int any = 0, under = 0;
                        for (int e8 = 0; e8 < 8; e8++)
                            any |= dep[e8] > 0;
                        if (ya > span[q][0] + 1e-3f)
                            for (int e8 = 0; e8 < 8; e8++)
                                under |= prev_dep[e8] > 0;
                        else if (ya < bi + 1e-3f)
                            under = 1; /* the block's underside: no ledge */
                        if (any && !under && nledge < MAX_LEDGES && !only) {
                            int square = ya - 0.1f * STEP > bi; /* faces on the edge all along just under it */
                            for (int e8 = 0; e8 < 8 && square; e8++)
                                square = pl_covered(c, axis, sign, edge, s0 + ((float)e8 + 0.5f) / 8, ya - 0.1f * STEP);
                            ledge[nledge][0] = (float)i, ledge[nledge][1] = ya, ledge[nledge][2] = (float)square, nledge++;
                        }
                        float below[8];
                        memcpy(below, prev_dep, sizeof below);
                        memcpy(prev_dep, dep, sizeof dep);
                        if (!want)
                            continue;
                        int ext_lo = lo < s0, ext_hi = hi > s0 + 1;
                        if (dep[0] != 0)
                            lo = s0;
                        if (dep[7] != 0)
                            hi = s0 + 1;
                        /* wound as the side it backs: counter-clockwise seen from outside; the ends
                           apart (a piece is laid on one whole s of the game's tiles); runs of eighths
                           at one depth together */
                        for (int e8 = 0; e8 < 8;) {
                            int f8 = e8;
                            while (f8 < 8 && fabsf(dep[f8] - dep[e8]) < 1e-3f)
                                f8++;
                            if (dep[e8] < 0) {
                                e8 = f8;
                                continue;
                            }
                            if (shut[q])
                                c->r7_shut++;
                            float pl = edge - (float)sign * (dep[e8] + BACK_IN);
                            float cut[4] = {e8 == 0 ? lo : s0 + (float)e8 / 8, s0 + (float)e8 / 8, s0 + (float)f8 / 8, f8 == 8 ? hi : s0 + (float)f8 / 8};
                            /* a run deeper than the run beside it goes on behind that one as far as
                               the step between them is deep (and a hundredth): a sight line past the
                               shallower run's end, slanting under it, meets this one (the slits
                               between the steps of a staircase, round 7) */
                            if (!(T34_MODE & 1073741824)) {
                                if (e8 > 0 && dep[e8 - 1] >= 0 && dep[e8 - 1] < dep[e8] - 1e-3f)
                                    cut[0] = fmaxf(s0, cut[1] - (dep[e8] - dep[e8 - 1]) - 0.02f);
                                if (f8 < 8 && dep[f8] >= 0 && dep[f8] < dep[e8] - 1e-3f)
                                    cut[3] = fminf(s0 + 1, cut[2] + (dep[e8] - dep[f8]) + 0.02f);
                                /* and past the cell's end, where the next cell's block goes on (its
                                   backing a hundredth in) */
                                if (e8 == 0 && ext_lo && dep[0] > 0)
                                    cut[0] = s0 - fminf(dep[0] + 0.02f, 0.5f);
                                if (f8 == 8 && ext_hi && dep[7] > 0)
                                    cut[3] = s0 + 1 + fminf(dep[7] + 0.02f, 0.5f);
                            }
                            /* ticket 70: a run laid again behind a round, over a step backed at the edge, goes on
                               down behind that step as far as it is deep (and two hundredths): a sight line through
                               the round's lowest see-through texels, slanting down, meets it there (bg111_07 11,11
                               at 135). Not into a staircase's bottom row, whose rock points stay open. */
                            float ext = ya;
                            if (only && dep[e8] > 0 && ya > span[q][0] + 1e-3f) {
                                int flat = 1;
                                for (int b8 = e8; b8 < f8; b8++)
                                    flat &= below[b8] <= 0;
                                if (flat)
                                    ext = fmaxf(ya - dep[e8] - 0.02f, fmaxf(span[q][0], c->stair ? bi + STEP : bi));
                            }
                            for (int q2 = 0; q2 < 3; q2++) {
                                if (cut[q2 + 1] - cut[q2] < 1e-3f)
                                    continue;
                                float quad[4][2] = {{cut[q2], ya}, {cut[q2 + 1], ya}, {cut[q2 + 1], yb}, {cut[q2], yb}};
                                int t0 = c->on / 3;
                                emit_back(c, axis, sign, pl, (const float (*)[2])quad, 4);
                                for (int kd = k - 1; ext < (float)(kd + 1) * STEP - 1e-3f; kd--) { /* a piece a row */
                                    float y0 = fmaxf(ext, (float)kd * STEP), y1 = fminf(ya, (float)(kd + 1) * STEP);
                                    float down[4][2] = {{cut[q2], y0}, {cut[q2 + 1], y0}, {cut[q2 + 1], y1}, {cut[q2], y1}};
                                    emit_back(c, axis, sign, pl, (const float (*)[2])down, 4);
                                }
                                if (!only)
                                    r70_note(c, t0, i, d, k);
                            }
                            e8 = f8;
                        }
                    }
                }
            }
        }
    return c->oom ? -1 : 0;
}

/* Round 7: lids. A top tile the game paints with cut-out texels at an edge (a
 * rounded corner, a worn rim) shows the sky inside its block once that edge is
 * a near one on a turned view: the ray through the cut-out goes into the block,
 * and nothing in it faces the camera. A copy of the cell's tops LID_IN under
 * them stops that ray in the tiles' own colours. A ray through a cut-out at a
 * far edge leaves the block before it is that deep (less than half a cell in,
 * at the camera's 30 degrees: 0.29), so the outline there stays the game's.
 * The cells next to one are lidded too (the ray may go on under their tops),
 * and where the one next to it is higher (a wall rising from the floor) a
 * skirt a hundredth inside the wall, facing the floor, LID_IN deep from the
 * floor's top, stops the ray that goes on into the wall under the floor. */
#define LID_IN 0.3f
static int cell_tops(const ctx *c, int cx, int cz, int *tt, int max, int *cut)
{
    const grid *g = &c->tops;
    int i = cz * g->w + cx, nt = 0, sl = 0;
    float area = 0;
    *cut = 0;
    for (int k = g->start[i]; k < g->start[i + 1] && nt < max; k++) {
        int t = g->idx[k];
        if ((c->hid && c->hid[t]) || N(c, t)[1] < 0.7f)
            continue;
        float mx = 0, mz = 0, my = 0, top;
        for (int j = 0; j < 3; j++)
            mx += P(c, t, j)[0] / 3, mz += P(c, t, j)[2] / 3, my += P(c, t, j)[1] / 3;
        if ((int)floorf(mx - g->x0) != cx || (int)floorf(mz - g->z0) != cz)
            continue;
        if (top_at(c, mx, mz, &top) && my < top - 1e-3f)
            continue; /* under a higher top (a floor under a roof) */
        if (N(c, t)[1] < 0.99f)
            *cut |= 2; /* sloped: no lid */
        float ar = 0.5f * fabsf((P(c, t, 1)[0] - P(c, t, 0)[0]) * (P(c, t, 2)[2] - P(c, t, 0)[2]) - (P(c, t, 2)[0] - P(c, t, 0)[0]) * (P(c, t, 1)[2] - P(c, t, 0)[2]));
        area += ar;
        tt[nt++] = t;
        const hs_vertex *vv = &c->v[3 * t];
        int ct = 0;
        for (int a = 0; a <= 32 && !ct; a++)
            for (int b = 0; a + b <= 32 && !ct; b++) {
                float wa = ((float)a + 0.25f) / 33, wb = ((float)b + 0.25f) / 33, wc = 1 - wa - wb;
                float tu = wa * vv[0].uv[0] + wb * vv[1].uv[0] + wc * vv[2].uv[0];
                float tv = wa * vv[0].uv[1] + wb * vv[1].uv[1] + wc * vv[2].uv[1];
                int ux = (int)floorf(tu * 2048), vy = (int)floorf(tv * 1024);
                ux = ux < 0 ? 0 : ux > 2047 ? 2047 : ux, vy = vy < 0 ? 0 : vy > 1023 ? 1023 : vy;
                ct = c->alpha[(size_t)vy * 2048 + (size_t)ux] < 128;
            }
        *cut |= ct;
    }
    (void)sl;
    if (area < 0.98f)
        *cut |= 2; /* the tops cover the cell only in part (a low wall, a post): no lid */
    return nt;
}

/* Is the point (s, y) of the side's edge plane covered by an opaque texel of a face on
 * that plane, facing out (the game's kept faces and the new ones so far; with only_new,
 * the new ones only)? */
static int plane_solid(const ctx *c, int axis, int sign, float edge, float ss, float yy, int only_new)
{
    int sa = axis == 0 ? 2 : 0;
    pl_ent k = {(int)roundf(edge) * 4 + (axis / 2) * 2 + (sign > 0), (int)floorf(ss), 0};
    int lo = 0, hi = pl_n;
    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (pl_cmp(&pl_e[m], &k) < 0)
            lo = m + 1;
        else
            hi = m;
    }
    for (int i = lo; i < pl_n && pl_e[i].key == k.key && pl_e[i].s == k.s; i++) {
        int t = pl_e[i].tri;
        if (only_new && t >= 0)
            continue;
        const hs_vertex *v0 = t >= 0 ? &c->v[3 * t] : &c->ov[3 * (-1 - t)];
        float A[2] = {v0[0].pos[sa], v0[0].pos[1]}, B[2] = {v0[1].pos[sa], v0[1].pos[1]}, C[2] = {v0[2].pos[sa], v0[2].pos[1]}, q[2] = {ss, yy}, w[3];
        if (!bary(A, B, C, q, w) || w[0] < -1e-4f || w[1] < -1e-4f || w[2] < -1e-4f)
            continue;
        float tu = w[0] * v0[0].uv[0] + w[1] * v0[1].uv[0] + w[2] * v0[2].uv[0];
        float tv = w[0] * v0[0].uv[1] + w[1] * v0[1].uv[1] + w[2] * v0[2].uv[1];
        int ux = (int)floorf(tu * 2048), vy = (int)floorf(tv * 1024);
        ux = ux < 0 ? 0 : ux > 2047 ? 2047 : ux, vy = vy < 0 ? 0 : vy > 1023 ? 1023 : vy;
        if (c->alpha[(size_t)vy * 2048 + (size_t)ux] >= 128)
            return 1;
    }
    return 0;
}

/* Does the side (the faces on its edge plane, facing out) show anything behind it in
 * the band [ya, yb]: a part of the band no face covers, or a face with cut-out
 * texels there (sampled on a grid)? A lid under the top would show through. */
static int band_open(const ctx *c, int axis, int sign, float edge, float s0, float ya, float yb)
{
    for (int a = 0; a < 16; a++)
        for (int b = 0; b < 6; b++)
            if (!plane_solid(c, axis, sign, edge, s0 + ((float)a + 0.5f) / 16, ya + (yb - ya) * ((float)b + 0.5f) / 6, 0))
                return 1;
    return 0;
}

static int build_lids(ctx *c)
{
    if (!(T34_MODE & 16777216) || !c->floats || !c->bot || !c->alpha)
        return 0;
    const grid *g = &c->tops;
    float lid = LID_IN;
    unsigned char *cutc = calloc((size_t)g->w * (size_t)g->d, 1);
    if (!cutc)
        return -1;
    int tt[64];
    for (int cz = 0; cz < g->d; cz++)
        for (int cx = 0; cx < g->w; cx++) {
            int cut;
            if (c->bot[cz * g->w + cx] == c->bot[cz * g->w + cx] && cell_tops(c, cx, cz, tt, 64, &cut) > 0)
                cutc[cz * g->w + cx] = (unsigned char)cut; /* bit 1: a cut-out texel; bit 2: no lid there */
        }
    static const int dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
    for (int cz = 0; cz < g->d && !c->oom; cz++)
        for (int cx = 0; cx < g->w && !c->oom; cx++) {
            int i = cz * g->w + cx, near = cutc[i] & 1;
            if (cutc[i] & 2)
                continue;
            float bi = c->bot[i], ti;
            if (bi != bi || !top_at(c, g->x0 + (float)cx + 0.5f, g->z0 + (float)cz + 0.5f, &ti))
                continue;
            for (int d = 0; d < 4; d++) {
                int x = cx + dx[d], z = cz + dz[d];
                if (x >= 0 && z >= 0 && x < g->w && z < g->d && (cutc[z * g->w + x] & 1))
                    near = 1;
            }
            if (!near)
                continue;
            int pit = 0; /* none on a pit's rim (round 6): the pit's own rock goes on under it */
            for (int d = 0; d < 4 && !pit; d++) {
                int axis = d < 2 ? 0 : 2, sign = d < 2 ? dx[d] : dz[d];
                float edge = axis == 0 ? g->x0 + (float)cx + (sign > 0 ? 1 : 0) : g->z0 + (float)cz + (sign > 0 ? 1 : 0);
                float s0 = axis == 0 ? g->z0 + (float)cz : g->x0 + (float)cx;
                float quad[4][2] = {{s0, ti - lid}, {s0 + 1, ti - lid}, {s0 + 1, ti}, {s0, ti}};
                pit = r6_offax_piece(c, axis, sign, edge, (const float (*)[2])quad, 4);
            }
            if (pit)
                continue;
            /* none where a side lets it show from outside: a side with no neighbour over the band
               the lid stands in, whose faces there are cut out (a parapet's rounded top) or missing */
            int shows = 0;
            for (int d = 0; d < 4 && !shows; d++) {
                int x = cx + dx[d], z = cz + dz[d];
                float tj;
                if (x >= 0 && z >= 0 && x < g->w && z < g->d && c->bot[z * g->w + x] == c->bot[z * g->w + x] &&
                    top_at(c, g->x0 + (float)x + 0.5f, g->z0 + (float)z + 0.5f, &tj) && tj >= ti - 1e-3f && c->bot[z * g->w + x] <= ti - lid)
                    continue;
                int axis = d < 2 ? 0 : 2, sign = d < 2 ? dx[d] : dz[d];
                float edge = axis == 0 ? g->x0 + (float)cx + (sign > 0 ? 1 : 0) : g->z0 + (float)cz + (sign > 0 ? 1 : 0);
                float s0 = axis == 0 ? g->z0 + (float)cz : g->x0 + (float)cx;
                shows = band_open(c, axis, sign, edge, s0, fmaxf(ti - lid - 0.05f, bi), ti - 0.01f);
            }
            if (shows) {
                c->r7_lid_open++;
                continue;
            }
            int cut, nt = cell_tops(c, cx, cz, tt, 64, &cut);
            c->r7_lids++;
            for (int k = 0; k < nt && !c->oom; k++) {
                int t = tt[k];
                float my = (P(c, t, 0)[1] + P(c, t, 1)[1] + P(c, t, 2)[1]) / 3;
                float dd = fminf(lid, my - bi - 0.05f);
                if (dd < 0.05f || !grow(c, 3))
                    continue;
                c->osrc[c->on / 3] = (uint32_t)(3 * t);
                if (c->flags & HS_RECORD_TILES)
                    memset(&c->oshow[c->on / 3], 0, sizeof *c->oshow);
                for (int j = 0; j < 3; j++) {
                    hs_vertex *v = &c->ov[c->on];
                    hs_colour_src *cs = &c->ocs[c->on];
                    *v = c->v[3 * t + j];
                    v->pos[1] -= dd;
                    v->nrm[0] = 1e-6f, v->nrm[2] = 1e-6f; /* unpaintable */
                    memset(cs, 0, sizeof *cs);
                    cs->src[0] = cs->src[1] = cs->src[2] = (uint32_t)(3 * t + j);
                    cs->w[0] = 1;
                    c->on++;
                }
            }
            if (!(cutc[i] & 1) || (T34_MODE & 33554432))
                continue;
            /* skirts: into each higher neighbour that is solid from the floor's top down LID_IN */
            for (int d = 0; d < 4 && !c->oom; d++) {
                int x = cx + dx[d], z = cz + dz[d];
                float tj;
                if (x < 0 || z < 0 || x >= g->w || z >= g->d)
                    continue;
                int j = z * g->w + x;
                if (c->bot[j] != c->bot[j] || !top_at(c, g->x0 + (float)x + 0.5f, g->z0 + (float)z + 0.5f, &tj) ||
                    tj < ti + MIN_DROP || c->bot[j] > ti - lid)
                    continue;
                int axis = d < 2 ? 0 : 2, sign = d < 2 ? dx[d] : dz[d];
                float edge = axis == 0 ? g->x0 + (float)cx + (sign > 0 ? 1 : 0) : g->z0 + (float)cz + (sign > 0 ? 1 : 0);
                float s0 = axis == 0 ? g->z0 + (float)cz : g->x0 + (float)cx;
                float ya = fmaxf(ti - lid, bi + 0.05f);
                float quad[4][2] = {{s0, ya}, {s0 + 1, ya}, {s0 + 1, ti}, {s0, ti}};
                /* faces back toward the floor: -sign (emit_back winds it by its sign) */
                emit_back(c, axis, -sign, edge + (float)sign * BACK_IN, (const float (*)[2])quad, 4);
                c->r7_skirts++;
            }
        }
    free(cutc);
    /* ledges: a copy of the cell's tops at the foot of a set-back wall (a rounded
       tower standing back from the cell's edge on a lower course), marked as lids */
    for (int l = 0; l < nledge && !c->oom; l++) {
        int i = (int)ledge[l][0], cx = i % g->w, cz = i / g->w, dup = 0, cut;
        int square = ledge[l][2] > 0.5f;
        for (int m = 0; m < nledge; m++) /* one per cell and height; square if any side's course is */
            if (m != l && (int)ledge[m][0] == i && fabsf(ledge[m][1] - ledge[l][1]) < 1e-3f) {
                dup |= m < l;
                square |= ledge[m][2] > 0.5f;
            }
        float ti;
        if (dup || !top_at(c, g->x0 + (float)cx + 0.5f, g->z0 + (float)cz + 0.5f, &ti))
            continue;
        int nt = cell_tops(c, cx, cz, tt, 64, &cut);
        if (cut & 2)
            continue;
        /* where the cell's top has cut-out texels (a rounded corner's) and the course under the
           ledge is square (faces on the edge all along one side, just under it), the
           ledge is laid with the tops of the nearest cell whose top has none, moved over: it is
           the top of that square course, and the sky would show through those texels
           (round 7: the wedges at bg111_11 270, bg111_05 90, bg111_07 90) */
        float mvx = 0, mvz = 0, sy = ti;
        if ((cut & 1) && square && !(T34_MODE & 1073741824)) {
            int best = -1, bd = 1 << 30, tt2[64], cut2, nt2 = 0;
            for (int r = 1; r <= 8 && best < 0; r++)
                for (int z = cz - r; z <= cz + r; z++)
                    for (int x = cx - r; x <= cx + r; x++) {
                        if ((abs(x - cx) != r && abs(z - cz) != r) || x < 0 || z < 0 || x >= g->w || z >= g->d)
                            continue;
                        int j = z * g->w + x, d2 = (x - cx) * (x - cx) + (z - cz) * (z - cz), n2;
                        float tj;
                        if (d2 >= bd || c->bot[j] != c->bot[j] || !top_at(c, g->x0 + (float)x + 0.5f, g->z0 + (float)z + 0.5f, &tj))
                            continue;
                        n2 = cell_tops(c, x, z, tt2, 64, &cut2);
                        if (n2 > 0 && cut2 == 0)
                            best = j, bd = d2;
                    }
            if (best >= 0) {
                int bx = best % g->w, bz = best / g->w;
                nt2 = cell_tops(c, bx, bz, tt2, 64, &cut2);
                if (nt2 > 0) {
                    memcpy(tt, tt2, sizeof(int) * (size_t)nt2), nt = nt2;
                    mvx = (float)(cx - bx), mvz = (float)(cz - bz);
                    top_at(c, g->x0 + (float)bx + 0.5f, g->z0 + (float)bz + 0.5f, &sy);
                    c->r7_ledge_solid++;
                }
            }
        }
        for (int k = 0; k < nt && !c->oom; k++) {
            int t = tt[k];
            if (!grow(c, 3))
                break;
            c->osrc[c->on / 3] = (uint32_t)(3 * t);
            if (c->flags & HS_RECORD_TILES)
                memset(&c->oshow[c->on / 3], 0, sizeof *c->oshow);
            for (int j = 0; j < 3; j++) {
                hs_vertex *v = &c->ov[c->on];
                hs_colour_src *cs = &c->ocs[c->on];
                *v = c->v[3 * t + j];
                v->pos[0] += mvx, v->pos[2] += mvz;
                v->pos[1] += ledge[l][1] - sy;
                v->nrm[0] = 1e-6f, v->nrm[2] = 1e-6f; /* unpaintable; a lid */
                memset(cs, 0, sizeof *cs);
                cs->src[0] = cs->src[1] = cs->src[2] = (uint32_t)(3 * t + j);
                cs->w[0] = 1;
                c->on++;
            }
        }
        c->r7_ledges++;
    }
    return c->oom ? -1 : 0;
}

/* Round 7: the game's rounded corners from behind. Where the game rounds a
 * block's corner (side triangles off the axes) a turned view can look at that
 * wall from behind through the opening the rounding leaves, and the game culls
 * it there: the sky shows. Each such triangle of a floating block is drawn again
 * facing the other way, in place, with its own texture and colours (as boards
 * are): seen from behind, the wall's inside. */
static int build_rounds(ctx *c)
{
    if (!(T34_MODE & 134217728) || !c->floats || !c->bot)
        return 0;
    const grid *g = &c->tops;
    for (int t = 0; t < c->tris && !c->oom; t++) {
        const float *n = N(c, t);
        if ((c->hid && c->hid[t]) || fabsf(n[1]) > 0.7f || fabsf(n[0]) >= SIDE_MIN || fabsf(n[2]) >= SIDE_MIN)
            continue;
        float mx = 0, mz = 0;
        for (int j = 0; j < 3; j++)
            mx += P(c, t, j)[0] / 3, mz += P(c, t, j)[2] / 3;
        int cx = (int)floorf(mx - g->x0), cz = (int)floorf(mz - g->z0);
        if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->d || c->bot[cz * g->w + cx] != c->bot[cz * g->w + cx])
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
            for (int k = 0; k < 3; k++)
                v->nrm[k] = -n[k];
            if (v->nrm[0] == 0)
                v->nrm[0] = 1e-6f; /* unpaintable */
            if (v->nrm[2] == 0)
                v->nrm[2] = 1e-6f;
            memset(cs, 0, sizeof *cs);
            cs->src[0] = cs->src[1] = cs->src[2] = (uint32_t)(3 * t + order[j]);
            cs->w[0] = 1;
            c->on++;
        }
        c->r7_rounds++;
    }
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
        /* round 8: no back for a board a turned view leaves out (it hung under the base alone) */
        if ((r8_mode(c) & 1) && c->hid && c->hid[t])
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
                      ((long long)lroundf(v->pos[1] / STEP) + 2048) * 2 + (axis ? 1 : 0) +
                      (v->nrm[axis] > 0 ? (1ll << 50) : 0); /* round 4: front faces level apart */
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
    if (a->front != b->front)
        return a->front - b->front;
    if (a->s != b->s)
        return a->s < b->s ? -1 : 1;
    if (a->k != b->k)
        return a->k < b->k ? -1 : 1;
    return *(const int *)x - *(const int *)y; /* a later line wins over an earlier one */
}

/* The edit for tile (axis, front, plane, s, k), or -1. ord holds the edits sorted. */
static int find_edit(const hs_edit *edits, const int *ord, int n, int axis, int front, float plane, int s, int k)
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        const hs_edit *e = &edits[ord[mid]];
        int less = e->axis != axis ? e->axis < axis : e->front != front ? e->front < front : e->s != s ? e->s < s : e->k < k;
        if (less)
            lo = mid + 1;
        else
            hi = mid;
    }
    int found = -1;
    for (; lo < n; lo++) {
        const hs_edit *e = &edits[ord[lo]];
        if (e->axis != axis || e->front != front || e->s != s || e->k != k)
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
    c->face_sign = e->front ? 1.0f : -1.0f; /* ticket 48: a front face points +a, and is wound so */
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
            o->pos[axis] = plane, o->pos[sa] = s, o->pos[1] = y, o->nrm[axis] = c->face_sign;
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
            if (e->front) /* as make_vertex lights a front face: its solid is on the -a side */
                near_light_at(c, axis, axis == 0 ? plane - EPS_PLANE : s, axis == 0 ? s : plane - EPS_PLANE,
                              axis == 0 ? plane + EPS_PLANE : s, axis == 0 ? s : plane + EPS_PLANE, y, &fcs[i]);
            else
                near_light(c, axis, plane, s, y, &fcs[i]);
            o->colour = c->v[3 * t].colour;
        }
        c->cur_show = *e;
        emit_poly(c, axis, (const float (*)[2])pts, fan, fcs, n, (uint32_t)(3 * t));
    }
    c->face_sign = -1;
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
        if (unpaintable(&tri[0]) || (tri[0].nrm[0] == 0 && tri[0].nrm[2] == 0))
            continue; /* a board's other side: no tile the editor can name (ticket 33); a lid */
        int axis = tri[0].nrm[0] != 0 ? 0 : 2, sa = axis == 0 ? 2 : 0, front = tri[0].nrm[axis] > 0;
        float cs = (tri[0].pos[sa] + tri[1].pos[sa] + tri[2].pos[sa]) / 3;
        float cy = (tri[0].pos[1] + tri[1].pos[1] + tri[2].pos[1]) / 3;
        /* ticket 48: a floating map's front faces (+a) are named like the -a ones, with front set */
        int ei = find_edit(edits, ord, n, axis, front, tri[0].pos[axis], (int)floorf(cs), (int)floorf(cy / STEP));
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
    for (int i = 0; i < n; i++) {
        if (edits[i].kind == HS_BASE || edits[i].kind == HS_FOOT) /* tickets 48, 60: applied with the base (r48_cuts) */
            used[i] = c->cut_used && c->cut_used[i], out->cuts += used[i];
        out->edited += used[i], out->missed += !used[i];
    }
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

/* ---- ticket 63: rounded corners closed round at the back ---- */

/* The game rounds the corners of its towers and bastions with side faces off
 * the grid's axes, two or more facets to a quarter circle, and models every
 * quarter but the one facing -x and -z, which the Default View never sees. The
 * walls build_axis puts on the grid then close that corner square, under a top
 * the atlas paints round, and stand in front of the game's own quarters facing
 * -x+z and +x-z.
 * - An arc is a chain of the game's off-axis side facets facing one quarter;
 *   its centre and radius come from its ends on the axis lines.
 * - A solid's -x-z corner is round when the arc of its -x side (facing -x+z)
 *   and the arc of its -z side (facing +x-z) have the same radius, and the top
 *   runs on whole along both sides between them. Its centre is the first's x
 *   and the second's z.
 * - At each height step where the new walls close that corner square on both
 *   sides, those walls go, and the corner takes the solid's arc facing +x+z
 *   turned half round about the solid's centre (a turn keeps the picture the
 *   right way round); with no such arc, the -x side's arc mirrored across, or
 *   else the -z side's. A step the source lacks takes its nearest step, as a
 *   wall's tile wraps.
 * - A new wall standing in front of one of the game's own arcs goes where that
 *   arc closes the solid at the wall's heights.
 * Only the walls of build_axis (the output's first nax vertices) are touched;
 * the new facets are lit as the walls are (near light). A map with no such
 * corner is built byte for byte as before. */

typedef struct {
    int q;                   /* the quarter the normal faces: bit 0 +x, bit 1 +z (3 +x+z, 2 -x+z, 1 +x-z) */
    float cx, cz, r, lo, hi; /* centre, radius, heights */
    float len;               /* its length in plan */
    int first, n;            /* its facets: r63_t[first .. first + n) */
} r63_arc;

static int r63_quarter(const float *n)
{
    float h = sqrtf(n[0] * n[0] + n[2] * n[2]);
    if (fabsf(n[1]) > 0.5f || h < 1e-6f || fabsf(n[0]) < 0.17f * h || fabsf(n[2]) < 0.17f * h)
        return -1;
    return (n[0] > 0) | (n[2] > 0) << 1;
}

/* A facet's two ends in plan (a vertical triangle has two distinct x, z points). */
static int r63_ends(const ctx *c, int t, float e[2][2])
{
    int m = 0;
    for (int i = 0; i < 3; i++) {
        float x = roundf(P(c, t, i)[0] * 1024.0f) / 1024.0f, z = roundf(P(c, t, i)[2] * 1024.0f) / 1024.0f;
        int j = 0;
        while (j < m && !(e[j][0] == x && e[j][1] == z))
            j++;
        if (j < m)
            continue;
        if (m == 2)
            return 0;
        e[m][0] = x, e[m][1] = z, m++;
    }
    if (m == 2 && (e[1][0] < e[0][0] || (e[1][0] == e[0][0] && e[1][1] < e[0][1]))) {
        float s[2] = {e[0][0], e[0][1]};
        e[0][0] = e[1][0], e[0][1] = e[1][1], e[1][0] = s[0], e[1][1] = s[1];
    }
    return m == 2;
}

static int r63_find(int *par, int i)
{
    while (par[i] != i)
        i = par[i] = par[par[i]];
    return i;
}

/* The game's arcs. *tris holds each arc's facets in turn. Returns how many, -1 if out of memory. */
static int r63_arcs(const ctx *c, r63_arc **out, int **tris)
{
    *out = NULL, *tris = NULL;
    int nf = 0;
    for (int t = 0; t < c->tris; t++)
        nf += r63_quarter(N(c, t)) > 0;
    if (nf == 0)
        return 0;
    int *ft = malloc(sizeof(int) * (size_t)nf), *fs = malloc(sizeof(int) * (size_t)nf);
    float(*se)[2][2] = malloc(sizeof *se * (size_t)nf);
    int *sq = malloc(sizeof(int) * (size_t)nf), *par = malloc(sizeof(int) * (size_t)nf);
    int *ord = malloc(sizeof(int) * (size_t)nf);
    r63_arc *A = calloc((size_t)nf, sizeof *A);
    int na = 0, ns = 0, n = 0;
    if (!ft || !fs || !se || !sq || !par || !ord || !A) {
        na = -1;
        goto done;
    }
    for (int t = 0; t < c->tris; t++) {
        int q = r63_quarter(N(c, t));
        float e[2][2];
        if (q <= 0 || !r63_ends(c, t, e))
            continue;
        int s = 0; /* its segment: facets of one quarter with the same two ends */
        while (s < ns && !(sq[s] == q && se[s][0][0] == e[0][0] && se[s][0][1] == e[0][1] && se[s][1][0] == e[1][0] &&
                           se[s][1][1] == e[1][1]))
            s++;
        if (s == ns)
            memcpy(se[ns], e, sizeof e), sq[ns] = q, par[ns] = ns, ns++;
        ft[n] = t, fs[n] = s, n++;
    }
    for (int i = 0; i < ns; i++) /* chains: segments of one quarter sharing an end */
        for (int j = 0; j < i; j++)
            if (sq[i] == sq[j])
                for (int a = 0; a < 2; a++)
                    for (int b = 0; b < 2; b++)
                        if (se[i][a][0] == se[j][b][0] && se[i][a][1] == se[j][b][1])
                            par[r63_find(par, i)] = r63_find(par, j);
    for (int i = 0; i < ns; i++) {
        if (r63_find(par, i) != i)
            continue;
        float x0 = 1e30f, x1 = -1e30f, z0 = 1e30f, z1 = -1e30f, len = 0;
        int segs = 0;
        for (int j = 0; j < ns; j++)
            if (r63_find(par, j) == i) {
                segs++;
                len += hypotf(se[j][1][0] - se[j][0][0], se[j][1][1] - se[j][0][1]);
                for (int a = 0; a < 2; a++)
                    x0 = fminf(x0, se[j][a][0]), x1 = fmaxf(x1, se[j][a][0]), z0 = fminf(z0, se[j][a][1]),
                    z1 = fmaxf(z1, se[j][a][1]);
            }
        r63_arc a = {sq[i], sq[i] & 1 ? x0 : x1, sq[i] & 2 ? z0 : z1, x1 - x0, 0, 0, len, 0, 0};
        if (segs < 2 || a.r < 0.1f || fabsf((z1 - z0) - a.r) > 0.01f)
            continue; /* a quarter circle has two facets or more and spans as much along x as along z */
        int ok = 1, ends = 0;
        for (int j = 0; j < ns && ok; j++) /* every end about as far from the centre as the radius, two on the axes */
            if (r63_find(par, j) == i)
                for (int b = 0; b < 2; b++) {
                    float d = hypotf(se[j][b][0] - a.cx, se[j][b][1] - a.cz);
                    ok = d >= 0.9f * a.r && d <= 1.15f * a.r;
                    ends += fabsf(se[j][b][0] - a.cx) < 1e-3f || fabsf(se[j][b][1] - a.cz) < 1e-3f;
                }
        if (!ok || ends != 2)
            continue;
        a.first = 0, a.lo = 1e30f, a.hi = -1e30f;
        for (int k = 0; k < n; k++)
            if (r63_find(par, fs[k]) == i) {
                a.n++;
                for (int v = 0; v < 3; v++)
                    a.lo = fminf(a.lo, P(c, ft[k], v)[1]), a.hi = fmaxf(a.hi, P(c, ft[k], v)[1]);
            }
        sq[i] = -(na + 1); /* the root names its arc */
        A[na++] = a;
    }
    if (na > 0) { /* the facets, arc by arc */
        int *T = malloc(sizeof(int) * (size_t)n), at = 0;
        if (!T) {
            na = -1;
            goto done;
        }
        for (int k = 0; k < na; k++) {
            A[k].first = at, A[k].n = 0;
            for (int j = 0; j < n; j++) {
                int root = r63_find(par, fs[j]);
                if (sq[root] == -(k + 1))
                    T[at++] = ft[j], A[k].n++;
            }
        }
        *tris = T;
    }
done:
    free(ft), free(fs), free(se), free(sq), free(par), free(ord);
    if (na > 0)
        *out = A;
    else
        free(A);
    return na;
}

/* Area of facet t between heights y0 and y1, and its parts there (up to 5 corners, as weights of its vertices). */
static int r63_clip(const ctx *c, int t, float y0, float y1, float w[8][3], float *area)
{
    float a[8][3], ya[8], b[8][3], yb[8];
    int n = 3, m;
    for (int i = 0; i < 3; i++)
        a[i][0] = i == 0, a[i][1] = i == 1, a[i][2] = i == 2, ya[i] = P(c, t, i)[1];
    for (int pass = 0; pass < 2; pass++) {
        float lim = pass ? y1 : y0;
        m = 0;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            int pin = pass ? ya[i] <= lim : ya[i] >= lim, qin = pass ? ya[j] <= lim : ya[j] >= lim;
            if (pin)
                memcpy(b[m], a[i], sizeof b[m]), yb[m++] = ya[i];
            if (pin != qin) {
                float f = (lim - ya[i]) / (ya[j] - ya[i]);
                for (int k = 0; k < 3; k++)
                    b[m][k] = a[i][k] + f * (a[j][k] - a[i][k]);
                yb[m++] = lim;
            }
        }
        memcpy(a, b, sizeof a), memcpy(ya, yb, sizeof ya), n = m;
    }
    *area = 0;
    float p[8][3];
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 3; k++)
            p[i][k] = a[i][0] * P(c, t, 0)[k] + a[i][1] * P(c, t, 1)[k] + a[i][2] * P(c, t, 2)[k];
    for (int i = 1; i + 1 < n; i++) {
        float u[3] = {p[i][0] - p[0][0], p[i][1] - p[0][1], p[i][2] - p[0][2]};
        float v[3] = {p[i + 1][0] - p[0][0], p[i + 1][1] - p[0][1], p[i + 1][2] - p[0][2]};
        float x = u[1] * v[2] - u[2] * v[1], y = u[2] * v[0] - u[0] * v[2], z = u[0] * v[1] - u[1] * v[0];
        *area += 0.5f * sqrtf(x * x + y * y + z * z);
    }
    if (w)
        memcpy(w, a, sizeof(float) * 3 * (size_t)n);
    return n;
}

/* Does arc a close the whole band y0..y1 (its facets, the ones a turned view draws)? */
static int r63_covers(const ctx *c, const r63_arc *a, const int *T, float y0, float y1)
{
    if (y1 - y0 < MIN_DROP || y0 < a->lo - 1e-3f || y1 > a->hi + 1e-3f)
        return 0;
    double s = 0;
    for (int k = 0; k < a->n; k++) {
        float ar;
        if (c->hid && c->hid[T[a->first + k]])
            continue;
        r63_clip(c, T[a->first + k], y0, y1, NULL, &ar);
        s += ar;
    }
    return s >= 0.9 * a->len * (y1 - y0); /* a tower's top step dips a little at the arc's middle (bg006_01) */
}

/* Does any of arc a stand between heights y0 and y1? */
static int r63_some(const ctx *c, const r63_arc *a, const int *T, float y0, float y1)
{
    for (int k = 0; k < a->n; k++) {
        float ar;
        r63_clip(c, T[a->first + k], y0 + 1e-3f, y1 - 1e-3f, NULL, &ar);
        if (ar > 1e-4f)
            return 1;
    }
    return 0;
}

/* Is new wall triangle t (of build_axis: normal -axis) on the plane, and within s0..s1 along it?
 * 1 inside, -1 overlapping it and running past its ends, 0 elsewhere. */
static int r63_wall(const ctx *c, int t, int axis, float plane, float s0, float s1)
{
    const hs_vertex *v = &c->ov[3 * t];
    int sa = axis == 0 ? 2 : 0;
    if (v->nrm[axis] != -1.0f || v->nrm[sa] != 0)
        return 0;
    float lo = 1e30f, hi = -1e30f;
    for (int i = 0; i < 3; i++) {
        if (fabsf(v[i].pos[axis] - plane) > EPS_PLANE)
            return 0;
        lo = fminf(lo, v[i].pos[sa]), hi = fmaxf(hi, v[i].pos[sa]);
    }
    if (hi <= s0 + 1e-3f || lo >= s1 - 1e-3f)
        return 0;
    return lo >= s0 - 1e-3f && hi <= s1 + 1e-3f ? 1 : -1;
}

/* A piece another builder laid just behind a wall's plane (within 0.03), facing as the wall does, within s0..s1:
   1, a narrow one (under 0.1 wide), the closer of the wall's joint with the game's round, which goes with the
   wall; 2, the wall's backing, which goes only where the game's round is solid (it can be see-through, and the
   backing closes it there); 0, anything else. */
static int r63_strip(const ctx *c, int t, int axis, float plane, float s0, float s1)
{
    const hs_vertex *v = &c->ov[3 * t];
    int sa = axis == 0 ? 2 : 0;
    if (v->nrm[axis] != -1.0f || v->nrm[sa] != 0)
        return 0;
    float lo = 1e30f, hi = -1e30f;
    for (int i = 0; i < 3; i++) {
        if (v[i].pos[axis] < plane + 1e-3f || v[i].pos[axis] > plane + 0.03f)
            return 0;
        lo = fminf(lo, v[i].pos[sa]), hi = fmaxf(hi, v[i].pos[sa]);
    }
    if (lo < s0 - 0.03f || hi > s1 + 0.03f || hi <= s0 + 1e-3f || lo >= s1 - 1e-3f)
        return 0;
    return hi - lo < 0.1f ? 1 : 2;
}

/* Is arc a solid between heights y0 and y1: no cut-out texel on its facets there? */
static int r63_opaque(const ctx *c, const r63_arc *a, const int *T, float y0, float y1)
{
    if (!c->alpha)
        return 1;
    for (int k = 0; k < a->n; k++) {
        int t = T[a->first + k];
        float w[8][3], ar;
        int n = r63_clip(c, t, y0, y1, w, &ar);
        for (int i = 1; i + 1 < n; i++)
            for (int p = 0; p <= 8; p++)
                for (int q = 0; p + q <= 8; q++) {
                    float f0 = (0.5f + (float)p) / 9.5f, f1 = (0.5f + (float)q) / 9.5f, f2 = 1 - f0 - f1, u = 0, v = 0;
                    for (int j = 0; j < 3; j++) {
                        float b = f0 * w[0][j] + f1 * w[i][j] + f2 * w[i + 1][j];
                        u += b * c->v[3 * t + j].uv[0], v += b * c->v[3 * t + j].uv[1];
                    }
                    if (cut_texel(c, u, v))
                        return 0;
                }
    }
    return 1;
}

static float r63_tri_sy(const ctx *c, int t, int axis, float *y0, float *y1)
{
    const hs_vertex *v = &c->ov[3 * t];
    int sa = axis == 0 ? 2 : 0;
    *y0 = fminf(v[0].pos[1], fminf(v[1].pos[1], v[2].pos[1])), *y1 = fmaxf(v[0].pos[1], fmaxf(v[1].pos[1], v[2].pos[1]));
    return 0.5f * fabsf((v[1].pos[sa] - v[0].pos[sa]) * (v[2].pos[1] - v[0].pos[1]) -
                        (v[2].pos[sa] - v[0].pos[sa]) * (v[1].pos[1] - v[0].pos[1]));
}

#define R63_ROWS 512
typedef struct {
    double area[R63_ROWS];
    float y0[R63_ROWS], y1[R63_ROWS];
    char bad[R63_ROWS];
} r63_rows;

/* The new walls on a side of the corner, per height step. */
static void r63_scan(const ctx *c, int nax, int axis, float plane, float s0, float s1, int kmin, r63_rows *R)
{
    memset(R->area, 0, sizeof R->area), memset(R->bad, 0, sizeof R->bad);
    for (int k = 0; k < R63_ROWS; k++)
        R->y0[k] = 1e30f, R->y1[k] = -1e30f;
    for (int t = 0; t < nax / 3; t++) {
        int w = r63_wall(c, t, axis, plane, s0, s1);
        if (!w)
            continue;
        float y0, y1, ar = r63_tri_sy(c, t, axis, &y0, &y1);
        int k0 = (int)floorf(y0 / STEP + 1e-3f) - kmin, k1 = (int)floorf(y1 / STEP - 1e-3f) - kmin;
        for (int k = k0 < 0 ? 0 : k0; k <= k1 && k < R63_ROWS; k++) {
            if (w < 0 || k0 != k1) {
                R->bad[k] = 1;
                continue;
            }
            R->area[k] += ar, R->y0[k] = fminf(R->y0[k], y0), R->y1[k] = fmaxf(R->y1[k], y1);
        }
    }
}

static int r63_full(const r63_rows *R, int k, float len)
{
    return !R->bad[k] && R->y1[k] - R->y0[k] > MIN_DROP && R->area[k] >= 0.98 * len * (R->y1[k] - R->y0[k]);
}

/* How the source arc maps onto the corner: a half turn about (mx, mz), or a mirror across x = mx or z = mz. */
typedef struct {
    int kind; /* 0 turn, 1 mirror across z = mz (x kept), 2 mirror across x = mx, 3 in place (the arc itself) */
    float mx, mz;
} r63_map;

static void r63_place(const r63_map *m, const float *p, float *o)
{
    o[0] = m->kind == 1 || m->kind == 3 ? p[0] : 2 * m->mx - p[0];
    o[2] = m->kind == 2 || m->kind == 3 ? p[2] : 2 * m->mz - p[2];
    o[1] = p[1];
}

/* The corner's band y0..y1, from source arc a (its band moved by dy), placed by m. */
static void r63_emit(ctx *c, const r63_arc *a, const int *T, const r63_map *m, float y0, float y1, float dy)
{
    for (int k = 0; k < a->n && !c->oom; k++) {
        int t = T[a->first + k];
        float w[8][3], ar;
        int n = r63_clip(c, t, y0 + dy, y1 + dy, w, &ar);
        if (n < 3 || ar < 1e-6f)
            continue;
        const float *sn = N(c, t);
        float nrm[3] = {m->kind == 1 || m->kind == 3 ? sn[0] : -sn[0], sn[1], m->kind == 2 || m->kind == 3 ? sn[2] : -sn[2]};
        float h = sqrtf(nrm[0] * nrm[0] + nrm[2] * nrm[2]);
        int axis = fabsf(nrm[0]) >= fabsf(nrm[2]) ? 0 : 2;
        hs_vertex poly[8];
        hs_colour_src pcs[8];
        for (int i = 0; i < n; i++) {
            float p[3] = {0, 0, 0};
            hs_vertex *v = &poly[i];
            memset(v, 0, sizeof *v), memset(&pcs[i], 0, sizeof pcs[i]);
            for (int j = 0; j < 3; j++) {
                for (int d = 0; d < 3; d++)
                    p[d] += w[i][j] * P(c, t, j)[d];
                v->uv[0] += w[i][j] * c->v[3 * t + j].uv[0], v->uv[1] += w[i][j] * c->v[3 * t + j].uv[1];
                pcs[i].src[j] = (uint32_t)(3 * t + j), pcs[i].w[j] = w[i][j] < 0 ? 0 : w[i][j];
            }
            p[1] -= dy;
            if (fabsf(p[1] - y0) < 0.1f) /* a source step that dips at the arc's middle (its top one) fills its band */
                p[1] = y0;
            else if (fabsf(p[1] - y1) < 0.1f)
                p[1] = y1;
            r63_place(m, p, v->pos);
            memcpy(v->nrm, nrm, sizeof nrm);
            v->colour = c->v[3 * t].colour;
            float ix = nrm[0] / h * 0.05f, iz = nrm[2] / h * 0.05f;
            near_light_at(c, axis, v->pos[0] - ix, v->pos[2] - iz, v->pos[0] + ix, v->pos[2] + iz, v->pos[1], &pcs[i]);
        }
        if (c->alpha) { /* a corner of the game's facet on a see-through texel (the game hides it behind its next
                             face, which the copy doesn't have): the corner takes the nearest solid texel, up to 3 in */
            float mu = 0, mv = 0;
            for (int i = 0; i < n; i++)
                mu += poly[i].uv[0] / (float)n, mv += poly[i].uv[1] / (float)n;
            for (int i = 0; i < n; i++) {
                float du = mu - poly[i].uv[0], dv = mv - poly[i].uv[1], len = sqrtf(du * du * HS_ATLAS_W * HS_ATLAS_W +
                                                                                    dv * dv * HS_ATLAS_H * HS_ATLAS_H);
                for (int k = 1; k <= 3 && len > 6 && cut_texel(c, poly[i].uv[0], poly[i].uv[1]); k++)
                    poly[i].uv[0] += du / len, poly[i].uv[1] += dv / len;
            }
        }
        for (int i = 1; i + 1 < n; i++) {
            if (!grow(c, 3))
                return;
            int ids[3] = {0, i, i + 1};
            if (m->kind == 1 || m->kind == 2) /* a mirror turns the winding round */
                ids[1] = i + 1, ids[2] = i;
            c->osrc[c->on / 3] = (uint32_t)(3 * t);
            if (c->flags & HS_RECORD_TILES)
                memset(&c->oshow[c->on / 3], 0, sizeof *c->oshow);
            for (int j = 0; j < 3; j++)
                c->ov[c->on] = poly[ids[j]], c->ocs[c->on] = pcs[ids[j]], c->on++;
        }
    }
}


/* The highest top at (x, z) below height below (*y), if any. */
static int r63_floor(const ctx *c, float x, float z, float below, float *y)
{
    const grid *g = &c->tops;
    int cx = (int)floorf(x - g->x0), cz = (int)floorf(z - g->z0), found = 0;
    if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->d)
        return 0;
    int cell = cz * g->w + cx;
    float q[2] = {x, z};
    *y = -1e30f;
    for (int k = g->start[cell]; k < g->start[cell + 1]; k++) {
        int t = g->idx[k];
        float a[2] = {P(c, t, 0)[0], P(c, t, 0)[2]}, b[2] = {P(c, t, 1)[0], P(c, t, 1)[2]}, d[2] = {P(c, t, 2)[0], P(c, t, 2)[2]}, w[3];
        if (!bary(a, b, d, q, w) || !inside(w))
            continue;
        float h = w[0] * P(c, t, 0)[1] + w[1] * P(c, t, 1)[1] + w[2] * P(c, t, 2)[1];
        if (h < below && h > *y)
            *y = h, found = 1;
    }
    return found;
}

/* Clips a convex polygon (plan x, z, with weights of a source triangle's vertices) to the left of a->b. */
static int r63_cut(const float (*in)[5], int n, const float a[2], const float b[2], float (*out)[5])
{
    int m = 0;
    for (int i = 0; i < n; i++) {
        const float *p = in[i], *q = in[(i + 1) % n];
        float dp = (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]);
        float dq = (b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0]);
        if (dp >= 0)
            memcpy(out[m++], p, sizeof out[0]);
        if ((dp >= 0) != (dq >= 0)) {
            float f = dp / (dp - dq);
            for (int k = 0; k < 5; k++)
                out[m][k] = p[k] + f * (q[k] - p[k]);
            m++;
        }
    }
    return m;
}

/* The arc's ends as placed by m, in order about the corner's centre (cx, cz), from its -x end round to its -z end. */
static int r63_chain(const ctx *c, const r63_arc *a, const int *T, const r63_map *m, float cx, float cz, float (*pt)[2], int max)
{
    int n = 0;
    for (int k = 0; k < a->n; k++) {
        float e[2][2];
        if (!r63_ends(c, T[a->first + k], e))
            continue;
        for (int j = 0; j < 2; j++) {
            float p[3] = {e[j][0], 0, e[j][1]}, o[3];
            r63_place(m, p, o);
            int i = 0;
            while (i < n && !(fabsf(pt[i][0] - o[0]) < 1e-3f && fabsf(pt[i][1] - o[2]) < 1e-3f))
                i++;
            if (i == n && n < max)
                pt[n][0] = o[0], pt[n][1] = o[2], n++;
        }
    }
    float mx = 0, mz = 0; /* in order of angle about the centre, measured from the arc's mean direction */
    for (int i = 0; i < n; i++) {
        float dx = pt[i][0] - cx, dz = pt[i][1] - cz, L = sqrtf(dx * dx + dz * dz) + 1e-9f;
        mx += dx / L, mz += dz / L;
    }
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            float ai = atan2f(mx * (pt[i][1] - cz) - mz * (pt[i][0] - cx), mx * (pt[i][0] - cx) + mz * (pt[i][1] - cz));
            float aj = atan2f(mx * (pt[j][1] - cz) - mz * (pt[j][0] - cx), mx * (pt[j][0] - cx) + mz * (pt[j][1] - cz));
            if (aj < ai) {
                float t0 = pt[i][0], t1 = pt[i][1];
                pt[i][0] = pt[j][0], pt[i][1] = pt[j][1], pt[j][0] = t0, pt[j][1] = t1;
            }
        }
    return n;
}

/* A lid at height y over the square [sx0, sx0 + r] x [sz0, sz0 + r] left outside an arc (its ends pt, in
 * order), from the square's corner K: where a round band starts above a square one, or the floor under the
 * arc lies lower than the walls around it. The top of a neighbour across the -x side (sides bit 0) or the -z
 * side (bit 1), as high as y or nearly, laid over the square as build_lids lays a cell's top (its own UVs and
 * colours, moved), cut to the part outside the arc. Drawn on turned views only. */
static void r63_lid(ctx *c, const float (*pt)[2], int n, const float K[2], float sx0, float sz0, float r, int sides, float y)
{
    const grid *g = &c->tops;
    float best = STEP / 2;
    int side = -1;
    for (int sd = 0; sd < 2; sd++) { /* the neighbour across -x (sd 0) or -z (sd 1) nearest y */
        float h, x = sx0 + r / 2 - (sd ? 0 : r), z = sz0 + r / 2 - (sd ? r : 0);
        if ((sides >> sd & 1) && top_at(c, x, z, &h) && fabsf(h - y) < best)
            best = fabsf(h - y), side = sd;
    }
    float ox = side == 0 ? -r : 0, oz = side == 1 ? -r : 0; /* the source region is the square moved by (ox, oz) */
    if (side < 0)
        side = 2; /* none near: the solid's own top over the square, lowered (as build_lids does) */
    int tt[64], cut;
    int cx = (int)floorf(sx0 + r / 2 - g->x0), cz = (int)floorf(sz0 + r / 2 - g->z0);
    if (side == 2 && c->stair && c->alpha && cx >= 0 && cz >= 0 && cx < g->w && cz < g->d &&
        cell_tops(c, cx, cz, tt, 64, &cut) > 0 && (cut & 1)) {
        /* ticket 70: on a staircase map, where that top has cut-out texels (its rounded corner, the very part
           the lid lies under) the lid would let the sight through into the block (bg111_07 11,11 at 135, once
           the backing in front of it went): the top of the nearest cell whose top has none, moved over, as
           build_lids lays a ledge */
        int bd = 1 << 30, bx = -1, bz = -1, cut2;
        for (int rr = 1; rr <= 8 && bx < 0; rr++)
            for (int z = cz - rr; z <= cz + rr; z++)
                for (int x = cx - rr; x <= cx + rr; x++) {
                    if ((abs(x - cx) != rr && abs(z - cz) != rr) || x < 0 || z < 0 || x >= g->w || z >= g->d)
                        continue;
                    int j = z * g->w + x, d2 = (x - cx) * (x - cx) + (z - cz) * (z - cz);
                    if (d2 < bd && c->bot && c->bot[j] == c->bot[j] && cell_tops(c, x, z, tt, 64, &cut2) > 0 && cut2 == 0)
                        bd = d2, bx = x, bz = z;
                }
        if (bx >= 0)
            ox = (float)(bx - cx), oz = (float)(bz - cz);
    }
    int x0 = (int)floorf(sx0 + ox - g->x0 + 1e-3f), x1 = (int)floorf(sx0 + r + ox - g->x0 - 1e-3f),
        z0 = (int)floorf(sz0 + oz - g->z0 + 1e-3f), z1 = (int)floorf(sz0 + r + oz - g->z0 - 1e-3f);
    for (int gz = z0; gz <= z1; gz++)
        for (int gx = x0; gx <= x1; gx++) {
            if (gx < 0 || gz < 0 || gx >= g->w || gz >= g->d)
                continue;
            int cell = gz * g->w + gx;
            for (int q = g->start[cell]; q < g->start[cell + 1] && !c->oom; q++) {
                int t = g->idx[q];
                float mx = 0, mz = 0, my = 0, top;
                for (int j = 0; j < 3; j++)
                    mx += P(c, t, j)[0] / 3, mz += P(c, t, j)[2] / 3, my += P(c, t, j)[1] / 3;
                if (N(c, t)[1] < 0.99f || (c->hid && c->hid[t]) || (int)floorf(mx - g->x0) != gx || (int)floorf(mz - g->z0) != gz ||
                    (side < 2 && fabsf(my - y) > STEP / 2) || (top_at(c, mx, mz, &top) && my < top - 1e-3f))
                    continue;
                for (int i = 0; i + 1 < n; i++) { /* the fan from the square's corner over the arc */
                    float poly[12][5], tmp[12][5];
                    for (int j = 0; j < 3; j++)
                        poly[j][0] = P(c, t, j)[0] - ox, poly[j][1] = P(c, t, j)[2] - oz, poly[j][2] = j == 0, poly[j][3] = j == 1,
                        poly[j][4] = j == 2;
                    int m = 3;
                    const float *f[3] = {K, pt[i], pt[i + 1]};
                    float o = (f[1][0] - f[0][0]) * (f[2][1] - f[0][1]) - (f[1][1] - f[0][1]) * (f[2][0] - f[0][0]);
                    for (int e = 0; e < 3 && m >= 3; e++) {
                        const float *a = f[e], *b = f[(e + 1) % 3];
                        m = o > 0 ? r63_cut((const float (*)[5])poly, m, a, b, tmp) : r63_cut((const float (*)[5])poly, m, b, a, tmp);
                        memcpy(poly, tmp, sizeof(float) * 5 * (size_t)m);
                    }
                    for (int j = 1; j + 1 < m && !c->oom; j++) {
                        if (!grow(c, 3))
                            break;
                        int ids[3] = {0, j, j + 1};
                        float ax = poly[j][0] - poly[0][0], az = poly[j][1] - poly[0][1], bx = poly[j + 1][0] - poly[0][0],
                              bz = poly[j + 1][1] - poly[0][1];
                        if ((az * bx - ax * bz) * (float)c->winding < 0) /* wound as the game's tops, facing up */
                            ids[1] = j + 1, ids[2] = j;
                        c->osrc[c->on / 3] = (uint32_t)(3 * t);
                        if (c->flags & HS_RECORD_TILES)
                            memset(&c->oshow[c->on / 3], 0, sizeof *c->oshow);
                        for (int k = 0; k < 3; k++) {
                            const float *w = poly[ids[k]];
                            hs_vertex *v = &c->ov[c->on];
                            hs_colour_src *cs = &c->ocs[c->on];
                            memset(v, 0, sizeof *v), memset(cs, 0, sizeof *cs);
                            v->pos[0] = w[0], v->pos[1] = y, v->pos[2] = w[1];
                            v->nrm[0] = 1e-6f, v->nrm[1] = 1, v->nrm[2] = 1e-6f; /* unpaintable, turned views only */
                            for (int d = 0; d < 3; d++) {
                                v->uv[0] += w[2 + d] * c->v[3 * t + d].uv[0], v->uv[1] += w[2 + d] * c->v[3 * t + d].uv[1];
                                cs->src[d] = (uint32_t)(3 * t + d), cs->w[d] = w[2 + d] < 0 ? 0 : w[2 + d];
                            }
                            v->colour = c->v[3 * t].colour;
                            c->on++;
                        }
                    }
                }
            }
        }
}

/* The source band for y0..y1: the same band if the arc has it whole, else the nearest one it has (dy). */
static int r63_band(const ctx *c, const r63_arc *a, const int *T, float y0, float y1, float *dy)
{
    for (int j = 0; j < 4 * R63_ROWS; j++) {
        float d = (float)((j + 1) / 2) * STEP * (j & 1 ? 1.0f : -1.0f); /* 0, +1, -1, +2, -2 ... steps */
        if (j == 0)
            d = 0;
        if (r63_covers(c, a, T, y0 + d, y1 + d)) {
            *dy = d;
            return 1;
        }
    }
    return 0;
}

static int r63_top_on(const ctx *c, float x, float z, float h)
{
    float y;
    return top_at(c, x, z, &y) && y >= h - STEP / 2;
}

/* Does the solid's top run on whole along the line from (x0, z0) to (x1, z1), at about height h? */
static int r63_line(const ctx *c, float x0, float z0, float x1, float z1, float h)
{
    int n = (int)ceilf(fmaxf(fabsf(x1 - x0), fabsf(z1 - z0)) / 0.25f) + 1;
    for (int i = 0; i <= n; i++)
        if (!r63_top_on(c, x0 + (x1 - x0) * (float)i / (float)n, z0 + (z1 - z0) * (float)i / (float)n, h))
            return 0;
    return 1;
}



/* Is the cell at (x, z) part of the map's outside: no top at its centre, nor at the centre of any cell joined to
   it through cells without one, out to the grid's border? A gap that the map encloses (a pit with nothing under
   it) is not: past a round, the view would run down through it. */
static int r63_outside(const ctx *c, float x, float z)
{
    const grid *g = &c->tops;
    int w = g->w, d = g->d, n = w * d, cx = (int)floorf(x - g->x0), cz = (int)floorf(z - g->z0), out = 0, nq = 0;
    if (cx < 0 || cz < 0 || cx >= w || cz >= d)
        return 1;
    float u;
    if (top_at(c, g->x0 + (float)cx + 0.5f, g->z0 + (float)cz + 0.5f, &u))
        return 0;
    char *seen = calloc((size_t)n, 1);
    int *q = malloc((size_t)n * sizeof *q);
    if (!seen || !q) {
        free(seen), free(q);
        return 0;
    }
    q[nq++] = cz * w + cx, seen[cz * w + cx] = 1;
    for (int h = 0; h < nq && !out; h++) {
        int i = q[h] % w, k = q[h] / w;
        if (i == 0 || k == 0 || i == w - 1 || k == d - 1)
            out = 1;
        const int di[4] = {1, -1, 0, 0}, dk[4] = {0, 0, 1, -1};
        for (int j = 0; j < 4; j++) {
            int a = i + di[j], b = k + dk[j];
            if (a < 0 || b < 0 || a >= w || b >= d || seen[b * w + a])
                continue;
            seen[b * w + a] = 1;
            if (!top_at(c, g->x0 + (float)a + 0.5f, g->z0 + (float)b + 0.5f, &u))
                q[nq++] = b * w + a;
        }
    }
    free(seen), free(q);
    return out;
}

/* Does a solid stand at (x, z) over part of the heights y0..y1 (its top above y0, its underside below y1)? */
static int r63_solid_at(const ctx *c, float x, float z, float y0, float y1)
{
    float u;
    return top_at(c, x, z, &u) && u > y0 + 1e-3f && bottom_at(c, x, z) < y1 - 1e-3f;
}

/* Is the square outside a rounded corner open air at y0..y1 on its side across the wall at PLANE (on AXIS),
   which runs along s from S0 (the arc's end on the wall) to S1 (the square's corner)? A neighbour standing
   there at those heights closes it, so rounding there would show the neighbour's side the game never drew. */
static int r63_open(const ctx *c, int axis, float plane, float s0, float s1, float y0, float y1)
{
    for (int j = 0; j < 2; j++) {
        float s = j ? s1 + (s1 > s0 ? -0.1f : 0.1f) : (s0 + s1) / 2, x = axis == 0 ? plane - 0.05f : s,
              z = axis == 0 ? s : plane - 0.05f;
        if (r63_solid_at(c, x, z, y0, y1))
            return 0;
    }
    return 1;
}

/* The painted tiles a round took over (the user's edits name tiles on the square walls): for each tile of a
 * square wall a corner's round replaced, the half of the round it maps onto. The -x wall's tiles, from the
 * corner to the arc's end on the -x line, stretch over the round from its middle to that end; the -z wall's
 * likewise. Kept for r63_apply_edits, which runs after apply_edits on the same build. */
typedef struct {
    int axis, s, k, t0, t1, nh;
    float plane, base, r, y0, y1, X, Z, h[13][2]; /* h: the half, from the round's middle to its end */
} r63_tile;
static r63_tile *r63_tiles;
static int r63_ntiles, r63_captiles;

static void r63_note_corner(ctx *c, const r63_arc *src, const int *T, const r63_map *m, float cx, float cz, float X, float Z,
                            float r, float y0, float y1, int t0, int t1)
{
    float pt[24][2], L[24];
    int np = r63_chain(c, src, T, m, cx, cz, pt, 24), rr = (int)roundf(r);
    if (np < 2 || np > 12 || rr < 1)
        return;
    if (fabsf(pt[0][0] - X) > 1e-3f) /* from the end on the -x line */
        for (int i = 0; i < np / 2; i++) {
            float a = pt[i][0], b = pt[i][1];
            pt[i][0] = pt[np - 1 - i][0], pt[i][1] = pt[np - 1 - i][1], pt[np - 1 - i][0] = a, pt[np - 1 - i][1] = b;
        }
    if (fabsf(pt[0][0] - X) > 1e-3f || fabsf(pt[np - 1][1] - Z) > 1e-3f)
        return;
    L[0] = 0;
    for (int i = 1; i < np; i++)
        L[i] = L[i - 1] + hypotf(pt[i][0] - pt[i - 1][0], pt[i][1] - pt[i - 1][1]);
    float half = L[np - 1] / 2, mid[2];
    int j = 1;
    while (j < np - 1 && L[j] < half - 1e-5f)
        j++;
    float f = (half - L[j - 1]) / fmaxf(L[j] - L[j - 1], 1e-9f);
    mid[0] = pt[j - 1][0] + f * (pt[j][0] - pt[j - 1][0]), mid[1] = pt[j - 1][1] + f * (pt[j][1] - pt[j - 1][1]);
    int k = (int)floorf((y0 + y1) / 2 / STEP);
    for (int side = 0; side < 2; side++) {
        r63_tile tl;
        memset(&tl, 0, sizeof tl);
        tl.axis = side ? 2 : 0, tl.plane = side ? Z : X, tl.base = side ? X : Z, tl.r = r, tl.k = k, tl.y0 = y0, tl.y1 = y1;
        tl.X = X, tl.Z = Z, tl.t0 = t0, tl.t1 = t1;
        tl.h[0][0] = mid[0], tl.h[0][1] = mid[1], tl.nh = 1;
        if (side == 0) /* the middle back to the -x end */
            for (int i = j - 1; i >= 0; i--)
                if (hypotf(pt[i][0] - tl.h[tl.nh - 1][0], pt[i][1] - tl.h[tl.nh - 1][1]) > 1e-4f)
                    tl.h[tl.nh][0] = pt[i][0], tl.h[tl.nh][1] = pt[i][1], tl.nh++;
        if (side == 1)
            for (int i = j; i < np; i++)
                if (hypotf(pt[i][0] - tl.h[tl.nh - 1][0], pt[i][1] - tl.h[tl.nh - 1][1]) > 1e-4f)
                    tl.h[tl.nh][0] = pt[i][0], tl.h[tl.nh][1] = pt[i][1], tl.nh++;
        if (tl.nh < 2)
            continue;
        for (int s = 0; s < rr; s++) {
            if (r63_ntiles == r63_captiles) {
                int cap = r63_captiles ? 2 * r63_captiles : 64;
                r63_tile *nt = realloc(r63_tiles, sizeof *nt * (size_t)cap);
                if (!nt)
                    return;
                r63_tiles = nt, r63_captiles = cap;
            }
            tl.s = (int)roundf(tl.base) + s;
            r63_tiles[r63_ntiles++] = tl;
        }
    }
}

/* Where on a tile's half (its g, 0 at the round's middle, 1 at the end) point (x, z) lies, and on which piece. */
static float r63_half_g(const r63_tile *tl, float x, float z, int *seg)
{
    float tot = 0, best = 1e30f, g = 0, at = 0;
    for (int i = 0; i + 1 < tl->nh; i++)
        tot += hypotf(tl->h[i + 1][0] - tl->h[i][0], tl->h[i + 1][1] - tl->h[i][1]);
    for (int i = 0; i + 1 < tl->nh; i++) {
        float ax = tl->h[i][0], az = tl->h[i][1], dx = tl->h[i + 1][0] - ax, dz = tl->h[i + 1][1] - az;
        float l2 = dx * dx + dz * dz, t = l2 > 0 ? ((x - ax) * dx + (z - az) * dz) / l2 : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        float ex = ax + t * dx - x, ez = az + t * dz - z, d = ex * ex + ez * ez, l = sqrtf(l2);
        if (d < best)
            best = d, g = (at + t * l) / fmaxf(tot, 1e-9f), *seg = i;
        at += l;
    }
    return g;
}

/* One piece of a painted tile laid on the round: tile-local polygon q (u along the wall, v up; n points), on
 * piece seg of the half, its texture from source triangle t (bary weights through the edit's map), or from the
 * edit's rectangle when t < 0 (then colours come from triangle tmpl of the output). */
static void r63_tile_poly(ctx *c, const r63_tile *tl, const hs_edit *e, int seg, const float (*q)[2], int n, int t, int tmpl)
{
    float tot = 0, g0 = 0, g1 = 0, at = 0;
    for (int i = 0; i + 1 < tl->nh; i++)
        tot += hypotf(tl->h[i + 1][0] - tl->h[i][0], tl->h[i + 1][1] - tl->h[i][1]);
    for (int i = 0; i + 1 < tl->nh; i++) {
        float l = hypotf(tl->h[i + 1][0] - tl->h[i][0], tl->h[i + 1][1] - tl->h[i][1]) / fmaxf(tot, 1e-9f);
        if (i == seg)
            g0 = at, g1 = at + l;
        at += l;
    }
    const float *A = tl->h[seg], *B = tl->h[seg + 1];
    float dx = B[0] - A[0], dz = B[1] - A[1], hl = hypotf(dx, dz);
    float nrm[3] = {dz / hl, 0, -dx / hl}, mx = (A[0] + B[0]) / 2, mz = (A[1] + B[1]) / 2;
    float ccx = tl->X + tl->r, ccz = tl->Z + tl->r; /* the round's centre: the normal points away from it */
    if (nrm[0] * (mx - ccx) + nrm[2] * (mz - ccz) < 0)
        nrm[0] = -nrm[0], nrm[2] = -nrm[2];
    int axis = fabsf(nrm[0]) >= fabsf(nrm[2]) ? 0 : 2;
    affine m1 = edit_affine(e, 1), m0 = edit_affine(e, 0);
    hs_vertex fan[16];
    hs_colour_src fcs[16];
    for (int i = 0; i < n && i < 16; i++) {
        float u = q[i][0], v = q[i][1], g = ((float)tl->s + u - tl->base) / tl->r, f = (g - g0) / fmaxf(g1 - g0, 1e-9f);
        hs_vertex *o = &fan[i];
        memset(o, 0, sizeof *o), memset(&fcs[i], 0, sizeof fcs[i]);
        o->pos[0] = A[0] + f * dx, o->pos[2] = A[1] + f * dz, o->pos[1] = ((float)tl->k + v) * STEP;
        memcpy(o->nrm, nrm, sizeof nrm);
        float tl2[2] = {u, v}, sq[2];
        if (t >= 0) {
            float sl[3][2], w[3] = {1, 0, 0}, sum = 0;
            aff_apply(&m1, tl2, sq);
            for (int j = 0; j < 3; j++)
                src_local(e, P(c, t, j), sl[j]);
            bary(sl[0], sl[1], sl[2], sq, w);
            for (int j = 0; j < 3; j++) {
                o->uv[0] += w[j] * c->v[3 * t + j].uv[0], o->uv[1] += w[j] * c->v[3 * t + j].uv[1];
                fcs[i].src[j] = (uint32_t)(3 * t + j), fcs[i].w[j] = w[j] < 0 ? 0 : w[j], sum += fcs[i].w[j];
            }
            for (int j = 0; j < 3; j++)
                fcs[i].w[j] = sum > 0 ? fcs[i].w[j] / sum : (j == 0);
            o->colour = c->v[3 * t].colour;
        } else {
            aff_apply(&m0, tl2, sq);
            o->uv[0] = e->rect[0] + sq[0] * (e->rect[2] - e->rect[0]), o->uv[1] = e->rect[3] - sq[1] * (e->rect[3] - e->rect[1]);
            fcs[i] = c->ocs[3 * tmpl], o->colour = c->ov[3 * tmpl].colour;
        }
        float ix = nrm[0] * 0.05f, iz = nrm[2] * 0.05f;
        near_light_at(c, axis, o->pos[0] - ix, o->pos[2] - iz, o->pos[0] + ix, o->pos[2] + iz, o->pos[1], &fcs[i]);
    }
    for (int i = 1; i + 1 < n && i + 1 < 16; i++) {
        const float *P0 = fan[0].pos, *P1 = fan[i].pos, *P2 = fan[i + 1].pos;
        float a[3] = {P1[0] - P0[0], P1[1] - P0[1], P1[2] - P0[2]}, b[3] = {P2[0] - P0[0], P2[1] - P0[1], P2[2] - P0[2]};
        float gx = a[1] * b[2] - a[2] * b[1], gy = a[2] * b[0] - a[0] * b[2], gz = a[0] * b[1] - a[1] * b[0];
        if (gx * gx + gy * gy + gz * gz < 1e-12f)
            continue;
        if (!grow(c, 3))
            return;
        int ids[3] = {0, i, i + 1};
        if ((gx * nrm[0] + gy * nrm[1] + gz * nrm[2]) * (float)c->winding < 0)
            ids[1] = i + 1, ids[2] = i;
        c->osrc[c->on / 3] = t >= 0 ? (uint32_t)(3 * t) : c->osrc[tmpl];
        if (c->flags & HS_RECORD_TILES)
            c->oshow[c->on / 3] = *e, c->oshow[c->on / 3].axis = tl->axis;
        for (int j = 0; j < 3; j++)
            c->ov[c->on] = fan[ids[j]], c->ocs[c->on] = fcs[ids[j]], c->on++;
    }
}

/* Clip polygon a (n points) to lo <= coordinate d <= hi. */
static int r63_clip_range(float (*a)[2], int n, int d, float lo, float hi)
{
    float b[16][2];
    for (int side = 0; side < 2; side++) {
        int m = 0;
        for (int i = 0; i < n && m < 14; i++) {
            const float *p = a[i], *q = a[(i + 1) % n];
            float dp = side ? hi - p[d] : p[d] - lo, dq = side ? hi - q[d] : q[d] - lo;
            if (dp >= 0)
                b[m][0] = p[0], b[m][1] = p[1], m++;
            if ((dp >= 0) != (dq >= 0)) {
                float t = dp / (dp - dq);
                b[m][0] = p[0] + t * (q[0] - p[0]), b[m][1] = p[1] + t * (q[1] - p[1]), m++;
            }
        }
        n = m;
        memcpy(a, b, sizeof(float[2]) * (size_t)n);
    }
    return n;
}

/* The user's painted tiles on the square walls the rounds replaced, laid over the rounds (r63_note_corner):
 * the round's own faces there go and the tile's source, cut as apply_edits cuts it, takes their place. Runs
 * before apply_edits; returns how many tiles landed that no square wall still shows (apply_edits counts them
 * missed), or -1. */
static int r63_apply_edits(ctx *c, const hs_edit *edits, int n)
{
    if (n <= 0 || r63_ntiles == 0) {
        free(r63_tiles), r63_tiles = NULL, r63_ntiles = r63_captiles = 0;
        return 0;
    }
    int nt = c->on / 3, rc = -1, extra = 0;
    int *ord = malloc(sizeof(int) * (size_t)n);
    char *drop = calloc((size_t)nt + 1, 1), *landed = calloc((size_t)n + 1, 1);
    if (!ord || !drop || !landed)
        goto done;
    for (int i = 0; i < n; i++)
        ord[i] = i;
    edit_base = edits;
    qsort(ord, (size_t)n, sizeof *ord, cmp_edit);
    for (int ti = 0; ti < r63_ntiles; ti++) {
        const r63_tile *tl = &r63_tiles[ti];
        int ei = find_edit(edits, ord, n, tl->axis, 0, tl->plane, tl->s, tl->k);
        if (ei < 0)
            continue;
        const hs_edit *e = &edits[ei];
        int srcs[64], nsrc = 0;
        if (e->kind == HS_SRC_SIDE || e->kind == HS_SRC_TOP)
            nsrc = edit_sources(c, e, srcs, 64);
        if (e->kind != HS_SRC_RECT && nsrc == 0)
            continue;
        float glo = ((float)tl->s - tl->base) / tl->r, ghi = ((float)tl->s + 1 - tl->base) / tl->r;
        int tmpl = -1;
        for (int t = tl->t0; t < tl->t1 && t < nt; t++) { /* the round's faces on this tile */
            const float *a = c->ov[3 * t].pos, *b = c->ov[3 * t + 1].pos, *d = c->ov[3 * t + 2].pos;
            float x = (a[0] + b[0] + d[0]) / 3, z = (a[2] + b[2] + d[2]) / 3;
            int seg, minus_x = (z - tl->Z) - (x - tl->X) > 0;
            if (minus_x != (tl->axis == 0))
                continue;
            float g = r63_half_g(tl, x, z, &seg);
            if (g < glo - 1e-4f || g > ghi + 1e-4f)
                continue;
            drop[t] = 1, tmpl = tmpl < 0 ? t : tmpl;
        }
        if (tmpl < 0)
            continue;
        float tot = 0, at = 0, L[13];
        for (int i = 0; i + 1 < tl->nh; i++)
            L[i] = hypotf(tl->h[i + 1][0] - tl->h[i][0], tl->h[i + 1][1] - tl->h[i][1]), tot += L[i];
        float v0 = fmaxf(0, tl->y0 / STEP - (float)tl->k), v1 = fminf(1, tl->y1 / STEP - (float)tl->k);
        affine m = edit_affine(e, 1), mi = aff_inverse(&m);
        for (int seg = 0; seg + 1 < tl->nh; seg++) {
            float g0 = at / tot, g1 = (at + L[seg]) / tot;
            at += L[seg];
            float u0 = fmaxf(0, g0 * tl->r + tl->base - (float)tl->s), u1 = fminf(1, g1 * tl->r + tl->base - (float)tl->s);
            if (u1 <= u0 + 1e-5f || v1 <= v0 + 1e-5f)
                continue;
            float q[16][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            if (e->kind == HS_SRC_RECT) {
                r63_tile_poly(c, tl, e, seg, (const float (*)[2])q, 4, -1, tmpl);
                continue;
            }
            for (int k = 0; k < nsrc; k++) { /* as recut: the tile in the source's own (u, v), cut by each triangle */
                int t = srcs[k];
                float sl[3][2], a[16][2], b[16][2];
                for (int j = 0; j < 3; j++)
                    src_local(e, P(c, t, j), sl[j]);
                float orient = poly_area((const float (*)[2])sl, 3) > 0 ? 1.0f : -1.0f;
                int np = 4;
                for (int j = 0; j < 4; j++)
                    aff_apply(&m, q[j], a[j]);
                for (int ed = 0; ed < 3 && np >= 3; ed++) {
                    np = clip_line((const float (*)[2])a, np, sl[ed], sl[(ed + 1) % 3], orient, b);
                    if (np > 13)
                        np = 0;
                    memcpy(a, b, sizeof(float[2]) * (size_t)np);
                }
                if (np < 3 || fabsf(poly_area((const float (*)[2])a, np)) < 1e-6f)
                    continue;
                for (int j = 0; j < np; j++) {
                    float tq[2];
                    aff_apply(&mi, a[j], tq);
                    b[j][0] = tq[0], b[j][1] = tq[1];
                }
                np = r63_clip_range(b, np, 0, u0, u1);
                if (np >= 3)
                    r63_tile_poly(c, tl, e, seg, (const float (*)[2])b, np, t, tmpl);
            }
        }
        landed[ei] = 1;
    }
    for (int i = 0; i < n; i++) { /* a landed tile that no wall of its own still showed was counted missed */
        if (!landed[i])
            continue;
        int had = 0;
        for (int t = 0; t < nt && !had; t++) {
            const hs_vertex *v = &c->ov[3 * t];
            if (drop[t] || v->nrm[edits[i].axis] != -1 || unpaintable(v) || fabsf(v->pos[edits[i].axis] - edits[i].plane) > 2e-3f)
                continue;
            int sa = edits[i].axis == 0 ? 2 : 0;
            float cs = (v[0].pos[sa] + v[1].pos[sa] + v[2].pos[sa]) / 3, cy = (v[0].pos[1] + v[1].pos[1] + v[2].pos[1]) / 3;
            had = (int)floorf(cs) == edits[i].s && (int)floorf(cy / STEP) == edits[i].k;
        }
        extra += !had;
    }
    int w = 0;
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
    rc = c->oom ? -1 : extra;
done:
    free(ord), free(drop), free(landed);
    free(r63_tiles), r63_tiles = NULL, r63_ntiles = r63_captiles = 0;
    return rc;
}

/* Ticket 70: a backing stands only behind a face drawn on its edge (round 7). r63_round_backs takes walls away
 * after the backings were laid, so on a staircase map (nothing under a column's foot) the backing of a wall it
 * takes went on hanging alone where the wall stood, a square pane in front of the round or beside it. The
 * backings of each side and row that lost a wall go with it (kill), and build_backs_in lays them again there
 * once the walls are gone: behind the round, as the game's own rounds are backed (cg_hit, by eighths), with
 * the staircase's rows as before (only the bottom row of rock points open). The sides and rows, in *out. */
static int r70_take(const ctx *c, int nax, char *kill, r70_spot **out)
{
    const grid *g = &c->tops;
    int n = 0, cap = 0;
    *out = NULL;
    for (int t = 0; t < nax / 3; t++) {
        if (!kill[t])
            continue;
        const hs_vertex *v = &c->ov[3 * t];
        int axis = v->nrm[0] == -1.0f ? 0 : v->nrm[2] == -1.0f ? 2 : -1, sa = axis == 0 ? 2 : 0;
        if (axis < 0)
            continue;
        float s = (v[0].pos[sa] + v[1].pos[sa] + v[2].pos[sa]) / 3, y = (v[0].pos[1] + v[1].pos[1] + v[2].pos[1]) / 3;
        int ce = (int)roundf(v[0].pos[axis] - (axis == 0 ? g->x0 : g->z0)), cs = (int)floorf(s - (axis == 0 ? g->z0 : g->x0));
        int cx = axis == 0 ? ce : cs, cz = axis == 0 ? cs : ce;
        if (cx < 0 || cz < 0 || cx >= g->w || cz >= g->d)
            continue;
        r70_spot sp = {cz * g->w + cx, axis == 0 ? 1 : 3, (int)floorf(y / STEP)};
        if (r70_has(*out, n, sp.cell, sp.d, sp.k))
            continue;
        if (n == cap) {
            cap = cap ? 2 * cap : 64;
            r70_spot *ns = realloc(*out, sizeof *ns * (size_t)cap);
            if (!ns) {
                free(*out), *out = NULL;
                return -1;
            }
            *out = ns;
        }
        (*out)[n++] = sp;
    }
    for (int b = 0; b < r70_n; b++)
        if (r70_has(*out, n, r70_backs[b].cell, r70_backs[b].d, r70_backs[b].k))
            for (int t = r70_backs[b].t0; t < r70_backs[b].t1; t++)
                kill[t] = 1;
    return n;
}

static int r63_round_backs(ctx *c, int nax)
{
    free(r63_tiles), r63_tiles = NULL, r63_ntiles = r63_captiles = 0;
    r63_arc *A;
    int *T, na = r63_arcs(c, &A, &T);
    if (na <= 0)
        return na;
    int kmin = (int)floorf(c->ground / STEP) - 2, rc = -1;
    int on0 = c->on / 3; /* the faces before the rounds: the walls on the grid (nax) and the other builders' */
    char *kill = calloc((size_t)on0 + 1, 1), *used = calloc((size_t)na, 1);
    r63_rows *R = malloc(2 * sizeof *R);
    if (!kill || !used || !R)
        goto done;
    for (;;) { /* corners, the closest pairs of a -x side's arc and a -z side's first */
        int bi = -1, bj = -1;
        float best = 1e30f;
        for (int i = 0; i < na; i++) {
            if (A[i].q != 2 || used[i])
                continue;
            for (int j = 0; j < na; j++) {
                const r63_arc *a = &A[i], *b = &A[j];
                if (b->q != 1 || used[j] || fabsf(a->r - b->r) > 0.01f || b->cx < a->cx - 0.01f || a->cz < b->cz - 0.01f)
                    continue;
                float cost = (b->cx - a->cx) + (a->cz - b->cz), h = fminf(a->hi, b->hi), x = a->cx - a->r + 0.05f,
                      z = b->cz - a->r + 0.05f;
                if (cost >= best || !r63_line(c, x, z, x, a->cz - 0.05f, h) || !r63_line(c, x, z, b->cx - 0.05f, z, h) ||
                    r63_top_on(c, x - 0.1f, b->cz - a->r / 2, h) || r63_top_on(c, a->cx - a->r / 2, z - 0.1f, h))
                    continue; /* the top runs on whole along both sides, and stops at the corner (its walls stand there) */
                best = cost, bi = i, bj = j;
            }
        }
        if (bi < 0)
            break;
        used[bi] = used[bj] = 1;
        const r63_arc *a = &A[bi], *b = &A[bj];
        float r = a->r, cx = a->cx, cz = b->cz, X = cx - r, Z = cz - r;
        r63_scan(c, nax, 0, X, Z, cz, kmin, &R[0]);
        r63_scan(c, nax, 2, Z, X, cx, kmin, &R[1]);
        /* The source: of the solid's +x+z arc turned, the -x side's arc mirrored and the -z side's, the
           one that has the most of the corner's height steps at their own heights (in that order if tied). */
        const r63_arc *cand[3] = {NULL, a, b};
        r63_map cm[3] = {{0, (cx + b->cx) / 2, (cz + a->cz) / 2}, {1, 0, (cz + a->cz) / 2}, {2, (cx + b->cx) / 2, 0}};
        for (int k = 0; k < na && !cand[0]; k++)
            if (A[k].q == 3 && fabsf(A[k].r - r) <= 0.01f && fabsf(A[k].cx - b->cx) < 1e-3f && fabsf(A[k].cz - a->cz) < 1e-3f)
                cand[0] = &A[k];
        int rows[R63_ROWS], nr = 0, has[3] = {0, 0, 0}, pick = -1;
        for (int k = 0; k < R63_ROWS; k++)
            if (r63_full(&R[0], k, r) && r63_full(&R[1], k, r) && fabsf(R[0].y0[k] - R[1].y0[k]) <= 1e-3f &&
                fabsf(R[0].y1[k] - R[1].y1[k]) <= 1e-3f)
                if ((!c->floats || (r63_covers(c, a, T, R[0].y0[k], R[0].y1[k]) && r63_covers(c, b, T, R[0].y0[k], R[0].y1[k]))) &&
                    r63_open(c, 0, X, cz, Z, R[0].y0[k], R[0].y1[k]) && r63_open(c, 2, Z, cx, X, R[0].y0[k], R[0].y1[k]))
                    rows[nr++] = k; /* on a floating map, only along the game's own sides: below them the base is square */
        for (int q = 0; q < 3; q++)
            for (int i = 0; i < nr && cand[q]; i++)
                has[q] += r63_covers(c, cand[q], T, R[0].y0[rows[i]], R[0].y1[rows[i]]);
        for (int q = 0; q < 3; q++)
            if (cand[q] && (pick < 0 || has[q] > has[pick]))
                pick = q;
        int prev = -2;
        for (int i = 0; i < nr && pick >= 0; i++) {
            float y0 = R[0].y0[rows[i]], y1 = R[0].y1[rows[i]], dy = 0;
            if (!r63_band(c, cand[pick], T, y0, y1, &dy))
                continue;
            for (int sd = 0; sd < 2; sd++)
                for (int t = 0; t < nax / 3; t++) {
                    float ty0, ty1;
                    if (r63_wall(c, t, sd ? 2 : 0, sd ? Z : X, sd ? X : Z, sd ? cx : cz) == 1) {
                        r63_tri_sy(c, t, sd ? 2 : 0, &ty0, &ty1);
                        if (ty0 >= y0 - 1e-3f && ty1 <= y1 + 1e-3f)
                            kill[t] = 1;
                    }
                }
            int t0 = c->on / 3;
            r63_emit(c, cand[pick], T, &cm[pick], y0, y1, dy);
            r63_note_corner(c, cand[pick], T, &cm[pick], cx, cz, X, Z, r, y0, y1, t0, c->on / 3);
            if (rows[i] != prev + 1 && y0 > bottom_at(c, X + 0.01f, Z + 0.01f) + MIN_DROP) { /* a round band's foot over more */
                float pt[24][2];
                int np = r63_chain(c, cand[pick], T, &cm[pick], cx, cz, pt, 24);
                float K[2] = {X, Z};
                r63_lid(c, (const float (*)[2])pt, np, K, X, Z, r, 3, y0);
            }
            prev = rows[i];
        }
    }
    /* Walls in front of the game's own arcs facing -x+z and +x-z go where the arc closes the solid at their
       heights. A whole step of wall running on from there (the walls hang to the map's lowest point, the game's
       arc may end higher) takes the arc's nearest step in its place, so the corner stays round and closed. */
    for (int i = 0; i < na; i++) {
        const r63_arc *a = &A[i];
        if (a->q != 1 && a->q != 2)
            continue;
        int axis = a->q == 2 ? 0 : 2;
        float plane = axis == 0 ? a->cx - a->r : a->cz - a->r, s0 = axis == 0 ? a->cz : a->cx;
        {   /* the square opens onto the cell past its far side: with nothing there and the map round it (a pit,
               sky below), its wall stays, square, or the view would run down through the pit */
            float u, fp = axis == 0 ? a->cz + a->r : a->cx + a->r, f0 = axis == 0 ? a->cx - a->r : a->cz - a->r;
            int open = 0;
            for (int j = 0; j < 2; j++) {
                float sj = j ? f0 + a->r - 0.01f : f0 + 0.01f;
                float qx = axis == 0 ? sj : fp + EPS_PLANE, qz = axis == 0 ? fp + EPS_PLANE : sj;
                open += top_at(c, qx, qz, &u) || r63_outside(c, qx, qz);
            }
            if (open < 2)
                continue;
        }
        for (int t = 0; t < on0; t++) { /* the walls, and the other builders' strips along them (a joint's closer) */
            float y0, y1;
            int wall = t < nax / 3 && r63_wall(c, t, axis, plane, s0, s0 + a->r) == 1;
            int strip = wall || kill[t] ? 0 : r63_strip(c, t, axis, plane, s0, s0 + a->r);
            if (kill[t] || (!wall && !strip))
                continue;
            r63_tri_sy(c, t, axis, &y0, &y1);
            float by0 = floorf(y0 / STEP + 1e-3f) * STEP, by1 = ceilf(y1 / STEP - 1e-3f) * STEP; /* its whole rows */
            if (wall ? r63_covers(c, a, T, y0, y1) && r63_open(c, axis, plane, s0, s0 + a->r, y0, y1)
                : strip == 1 ? y0 >= a->lo - 1e-3f && y1 <= a->hi + 1e-3f
                             : r63_covers(c, a, T, by0, by1) && r63_opaque(c, a, T, by0, by1))
                kill[t] = 1;
        }
        r63_scan(c, nax, axis, plane, s0, s0 + a->r, kmin, &R[0]);
        char *cov = calloc(R63_ROWS, 1);
        if (!cov)
            goto done;
        for (int k = 0; k < R63_ROWS; k++)
            cov[k] = r63_full(&R[0], k, a->r) && r63_covers(c, a, T, R[0].y0[k], R[0].y1[k]);
        for (int pass = 0; pass < 2; pass++) /* downwards from the arc, then upwards */
            for (int j = 0; j < R63_ROWS; j++) {
                int k = pass ? j : R63_ROWS - 1 - j, nb = pass ? k - 1 : k + 1;
                if (cov[k] || nb < 0 || nb >= R63_ROWS || !cov[nb] || !r63_full(&R[0], k, a->r))
                    continue;
                float y0 = R[0].y0[k], y1 = R[0].y1[k], dy;
                if (c->floats || r63_some(c, a, T, y0, y1) || !r63_open(c, axis, plane, s0, s0 + a->r, y0, y1) ||
                    !r63_band(c, a, T, y0, y1, &dy))
                    continue; /* only past the arc's ends: where some of it stands, the rest is the game's own gap */
                for (int t = 0; t < nax / 3; t++) {
                    float ty0, ty1;
                    if (!kill[t] && r63_wall(c, t, axis, plane, s0, s0 + a->r) == 1) {
                        r63_tri_sy(c, t, axis, &ty0, &ty1);
                        if (ty0 >= y0 - 1e-3f && ty1 <= y1 + 1e-3f)
                            kill[t] = 1;
                    }
                }
                r63_map m = {3, 0, 0};
                r63_emit(c, a, T, &m, y0, y1, dy);
                cov[k] = 2;
            }
        /* The square outside the arc now stands open where its walls went: a lower neighbour beyond its far side
           (past +x for an arc facing +x-z, past +z for one facing -x+z) shows its side there, which the game left
           out (the Default View never sees it) and the generator didn't build (the square was the solid's). That
           side is built as any other wall, from the neighbour's top down to its foot, within the open heights. */
        float lo_k = 1e30f, hi_k = -1e30f;
        for (int t = 0; t < nax / 3; t++)
            if (kill[t] && r63_wall(c, t, axis, plane, s0, s0 + a->r) == 1) {
                float y0, y1;
                r63_tri_sy(c, t, axis, &y0, &y1);
                lo_k = fminf(lo_k, y0), hi_k = fmaxf(hi_k, y1);
            }
        if (lo_k < hi_k) {
            int fa = axis == 0 ? 2 : 0; /* the far side's plane runs along the other axis */
            float fp = axis == 0 ? a->cz + a->r : a->cx + a->r, f0 = axis == 0 ? a->cx - a->r : a->cz - a->r, f1 = f0 + a->r;
            float U[2], L[2];
            int ok = 1;
            for (int j = 0; j < 2 && ok; j++) {
                float sj = j ? f1 - 0.01f : f0 + 0.01f, x = fa == 0 ? fp + EPS_PLANE : sj, z = fa == 0 ? sj : fp + EPS_PLANE;
                ok = top_at(c, x, z, &U[j]);
                U[j] = fminf(U[j], hi_k), L[j] = fmaxf(lo_k, bottom_at(c, x, z));
            }
            if (ok && (U[0] > L[0] + MIN_DROP || U[1] > L[1] + MIN_DROP)) {
                c->face_sign = -1;
                emit_span(c, fa, fp, f0, f1, L[0], L[1], fmaxf(U[0], L[0]), fmaxf(U[1], L[1]));
            }
        }
        /* The floor in the square outside the arc, under its lowest wall gone: where it lies lower than that
           wall's foot (the game drew no riser of the neighbour there, the Default View never sees it), a lid at
           the foot, like the neighbour's top. */
        float foot = 1e30f;
        for (int t = 0; t < nax / 3; t++)
            if (kill[t] && r63_wall(c, t, axis, plane, s0, s0 + a->r) == 1) {
                float y0, y1;
                r63_tri_sy(c, t, axis, &y0, &y1);
                foot = fminf(foot, y0);
            }
        float K[2] = {axis == 0 ? plane : a->cx + a->r, axis == 0 ? a->cz + a->r : plane};
        float fl, qx = K[0] + (axis == 0 ? 0.05f : -0.05f), qz = K[1] + (axis == 0 ? -0.05f : 0.05f);
        if (foot < 1e29f && foot > bottom_at(c, qx, qz) + MIN_DROP && (!r63_floor(c, qx, qz, foot + MIN_DROP, &fl) || fl < foot - MIN_DROP)) {
            float pt[24][2];
            r63_map m = {3, 0, 0};
            int np = r63_chain(c, a, T, &m, a->cx, a->cz, pt, 24);
            r63_lid(c, (const float (*)[2])pt, np, K, axis == 0 ? plane : a->cx, axis == 0 ? a->cz : plane, a->r, axis == 0 ? 1 : 2, foot);
        }
        free(cov);
    }
    r70_spot *redo = NULL;
    int nredo = c->stair ? r70_take(c, nax, kill, &redo) : 0;
    if (nredo < 0)
        goto done;
    int w = 0; /* drop the killed walls, keep the rest in order */
    for (int i = 0; i < c->on / 3; i++) {
        if (i < on0 && kill[i])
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
    for (int i = 0; i < r63_ntiles; i++) /* the walls dropped all stood before the rounds */
        r63_tiles[i].t0 -= c->on / 3 - w, r63_tiles[i].t1 -= c->on / 3 - w;
    c->on = 3 * w;
    if (nredo > 0 && build_backs_in(c, redo, nredo) < 0) /* ticket 70: laid again, behind the rounds */
        rc = -1;
    else
        rc = c->oom ? -1 : 0;
    free(redo);
done:
    free(A), free(T), free(kill), free(used), free(R);
    return rc;
}

int hs_build(const hs_vertex *mesh, int count, int flags, hs_faces *out)
{
    return hs_build_edited(mesh, count, flags, NULL, 0, out);
}

int hs_build_edited(const hs_vertex *mesh, int count, int flags, const hs_edit *edits, int nedits, hs_faces *out)
{
    return hs_build_full(mesh, count, flags, edits, nedits, NULL, out);
}

static int split_views(ctx *c, hs_faces *out);

/* Ticket 95: the game draws nothing at x <= 0. Measured on Golyat: a cut along
 * the world plane x = 0, per pixel, at every angle and zoom, whatever the
 * face's normal, colour, texture or winding. Every map's grid starts at x = 0,
 * so a wall on the map's x = 0 edge vanished whole on a turned view. Those
 * walls sit a 256th of a cell inside the edge instead, where the game draws
 * them; nothing else moves. */
#define X_EDGE_INSET (1.0f / 256)

static void inset_x_edge(hs_vertex *v, int n)
{
    for (int t = 0; t < n / 3; t++) {
        hs_vertex *p = v + 3 * t;
        if (fabsf(p[0].pos[0]) < 1e-4f && fabsf(p[1].pos[0]) < 1e-4f && fabsf(p[2].pos[0]) < 1e-4f)
            p[0].pos[0] = p[1].pos[0] = p[2].pos[0] = X_EDGE_INSET;
    }
}

int hs_build_full(const hs_vertex *mesh, int count, int flags, const hs_edit *edits, int nedits,
                  const uint8_t *cutout, hs_faces *out)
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
    if ((c.opaque = malloc((size_t)c.tris + 1)))
        memset(c.opaque, 2, (size_t)c.tris + 1);
    for (int a = 0; a < 2; a++)
        if ((c.partner[a] = malloc(sizeof(int) * (size_t)(c.tris + 1))))
            for (int t = 0; t < c.tris; t++)
                c.partner[a][t] = -2;
    if (cutout && (c.alpha = malloc((size_t)HS_ATLAS_W * HS_ATLAS_H))) /* the texels the game cuts out */
        for (size_t i = 0; i < (size_t)HS_ATLAS_W * HS_ATLAS_H; i++)
            c.alpha[i] = (cutout[i >> 3] >> (i & 7)) & 1 ? 0 : 255;
    for (int a = 0; c.alpha && a < 2; a++) /* ticket 46: the rounded corners, for face_behind */
        if ((c.slant[a] = malloc(sizeof(int) * (size_t)(c.tris + 1))))
            for (int t = 0; t < c.tris; t++) {
                const float *nr = N(&c, t);
                if (fabsf(nr[1]) <= 0.3f && nr[a ? 2 : 0] >= 0.3f && nr[a ? 2 : 0] < SIDE_MIN)
                    c.slant[a][c.nslant[a]++] = t;
            }
    if (c.alpha && (T34_MODE & 65536) && (c.holey = calloc((size_t)c.tris + 1, 1)))
        for (int t = 0; t < c.tris; t++) {
            const hs_vertex *vv = &mesh[3 * t];
            for (int a = 1; a < 9 && !c.holey[t]; a++)
                for (int b = 1; a + b < 10 && !c.holey[t]; b++) {
                    float wa = (float)a / 10, wb = (float)b / 10, wc = 1 - wa - wb;
                    float tu = wa * vv[0].uv[0] + wb * vv[1].uv[0] + wc * vv[2].uv[0];
                    float tv = wa * vv[0].uv[1] + wb * vv[1].uv[1] + wc * vv[2].uv[1];
                    int ux = (int)floorf(tu * 2048), vy = (int)floorf(tv * 1024);
                    ux = ux < 0 ? 0 : ux > 2047 ? 2047 : ux, vy = vy < 0 ? 0 : vy > 1023 ? 1023 : vy;
                    if (c.alpha[(size_t)vy * 2048 + (size_t)ux] == 0)
                        c.holey[t] = 1, c.r5_holey++;
                }
        }
    c.edits = edits, c.nedits = nedits; /* ticket 48: the base's cuts apply in build_bottoms */
    if (nedits > 0 && !(c.cut_used = calloc((size_t)nedits, 1)))
        goto done;
    c.stair = stair_map(mesh, count);
    if (build_bottoms(&c) < 0 || c.oom)
        goto done;
    if (c.alpha && !c.floats && (c.lid = malloc((size_t)c.tris + 1))) { /* ticket 46, round 2: see open_foot */
        memset(c.lid, 2, (size_t)c.tris + 1);
        if ((c.holed = malloc((size_t)c.tris + 1)))
            memset(c.holed, 2, (size_t)c.tris + 1);
        if (c.holed && (c.round = malloc(sizeof(int) * (size_t)(c.tris + 1))))
            for (int t = 0; t < c.tris; t++) {
                const float *nr = N(&c, t);
                if (fabsf(nr[1]) <= 0.3f && fabsf(nr[0]) >= 0.2f && fabsf(nr[2]) >= 0.2f)
                    c.round[c.nround++] = t;
            }
        else
            free(c.lid), free(c.holed), c.lid = NULL, c.holed = NULL;
    }
    mark_cut(&c);
    c.float_foot = NAN;
    c.face_sign = -1;
    if (build_axis(&c, 0, ups, nups) < 0 || build_axis(&c, 2, ups, nups) < 0)
        goto done;
    int nax = c.on; /* ticket 63: the walls on the grid, which r63_round_backs reshapes */
    if (build_fronts(&c) < 0 || build_backs(&c) < 0 || build_lids(&c) < 0 || build_rounds(&c) < 0 ||
        build_boards(&c) < 0 || r63_round_backs(&c, nax) < 0)
        goto done;
    int r63_landed = 0; /* ticket 63: painted tiles laid on the rounds, before apply_edits renumbers the faces */
    if ((r63_landed = r63_apply_edits(&c, edits, nedits)) < 0)
        goto done;
    if (nedits > 0 && apply_edits(&c, edits, nedits, out) < 0)
        goto done;
    out->missed -= r63_landed, out->edited += r63_landed;
    level_light(&c);
    if (sort_output(&c) < 0)
        goto done;
    inset_x_edge(c.ov, c.on);
    out->v = c.ov, out->cs = c.ocs, out->src_first = c.osrc, out->shows = c.oshow, out->count = c.on;
    c.ov = NULL, c.ocs = NULL, c.osrc = NULL, c.oshow = NULL;
    rc = split_views(&c, out);
    out->base = c.base, out->base_cells = c.base_cells, c.base = NULL; /* ticket 48: for the editor */
    if (rc < 0)
        hs_free(out);
done:
    out->stats = c.st;
    free(ups);
    free(c.tops.start), free(c.tops.idx), free(c.tops.part), free(c.tops.outx), free(c.tops.outz);
    free(c.tile);
    free(c.hid), free(c.holey), free(c.partner[0]), free(c.partner[1]), free(c.opaque);
    free(c.slant[0]), free(c.slant[1]), free(c.lid), free(c.round), free(c.holed);
    free(c.cut_used), free(c.cut_cell), free(c.cut_top), free(c.base);
    free(c.ufoot[0]), free(c.ufoot[1]), free(c.ulo[0]), free(c.ulo[1]);
    free(c.bot), free(c.sfoot), free(c.stair_cut), free(c.ffoot[0]), free(c.ffoot[1]), free(c.fback[0]), free(c.fback[1]), free(c.alpha), free(c.offax);
    for (int a = 0; a < 2; a++)
        for (int s = 0; s < 2; s++)
            free(c.side[a][s].start), free(c.side[a][s].idx);
    free(c.ov), free(c.ocs), free(c.osrc), free(c.oshow);
    free(pl_e), pl_e = NULL, pl_n = 0;
    free(r70_backs), r70_backs = NULL, r70_n = r70_cap = 0;
    free(cg_start), free(cg_idx), free(cg_info), cg_start = NULL, cg_idx = NULL, cg_info = NULL;
    free(mg_start), free(mg_idx), mg_start = NULL, mg_idx = NULL;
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

/* Ticket 34: which new triangles only a turned view draws (a floating map's
 * front faces, normal +x or +z, and its lids, an up normal with a trace of x
 * and of z: see build_lids), the Default View's subset of the output, and the
 * game's triangles a turned view leaves out. */
static int split_views(ctx *c, hs_faces *out)
{
    int nt = out->count / 3, n0 = 0;
    out->floating = c->floats;
    out->cutout_used = c->alpha != NULL;
    if (c->hid) {
        for (int t = 0; t < c->tris; t++)
            out->hidden_count += c->hid[t] != 0;
        if (out->hidden_count)
            out->hidden = c->hid, c->hid = NULL;
    }
    unsigned char *turned = calloc((size_t)nt + 1, 1);
    if (!turned)
        return -1;
    for (int t = 0; t < nt; t++) {
        const float *n = out->v[3 * t].nrm;
        int lid = n[1] > 0.7f && n[0] != 0 && n[2] != 0;
        turned[t] = n[0] > 0.5f || n[2] > 0.5f || lid;
        n0 += !turned[t];
    }
    if (n0 == nt) { /* nothing only a turned view draws: the Default View draws v */
        free(turned);
        out->v0 = out->v, out->src_first0 = out->src_first, out->count0 = out->count;
        return 0;
    }
    out->turned = turned;
    out->v0 = malloc(sizeof *out->v0 * (size_t)(3 * n0 + 1));
    out->src_first0 = malloc(sizeof *out->src_first0 * (size_t)(n0 + 1));
    out->of0 = malloc(sizeof *out->of0 * (size_t)(n0 + 1));
    if (!out->v0 || !out->src_first0 || !out->of0)
        return -1;
    for (int t = 0, k = 0; t < nt; t++)
        if (!turned[t]) {
            memcpy(&out->v0[3 * k], &out->v[3 * t], 3 * sizeof *out->v0);
            out->src_first0[k] = out->src_first[t], out->of0[k] = t, k++;
        }
    out->count0 = 3 * n0;
    return 0;
}

void hs_update_view_colours(const hs_vertex *mesh, hs_faces *f, int lit_here, int turned)
{
    if (turned || f->v0 == f->v) {
        for (int i = 0; i < f->count; i++)
            f->v[i].colour = blend(mesh, &f->cs[i], lit_here);
        return;
    }
    for (int k = 0; k < f->count0 / 3; k++)
        for (int j = 0; j < 3; j++)
            f->v0[3 * k + j].colour = blend(mesh, &f->cs[3 * f->of0[k] + j], lit_here);
}

void hs_update_colours(const hs_vertex *mesh, hs_faces *f, int lit_here)
{
    hs_update_view_colours(mesh, f, lit_here, 1);
    if (f->v0 != f->v)
        for (int k = 0; k < f->count0 / 3; k++)
            for (int j = 0; j < 3; j++)
                f->v0[3 * k + j].colour = f->v[3 * f->of0[k] + j].colour;
}

/* The triangles [*a, *b) of a list sorted by src whose source vertex is in [first, first + count). */
static void src_range(const uint32_t *src, int nt, int first, int count, int *a, int *b)
{
    int lo = 0, hi = nt;
    while (lo < hi) { /* first triangle with src >= first */
        int mid = (lo + hi) / 2;
        if (src[mid] < (uint32_t)first)
            lo = mid + 1;
        else
            hi = mid;
    }
    *a = lo;
    hi = nt;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (src[mid] < (uint32_t)(first + count))
            lo = mid + 1;
        else
            hi = mid;
    }
    *b = lo;
}

void hs_group_range(const hs_faces *f, int first, int count, int *start, int *n)
{
    int a, b;
    src_range(f->src_first, f->count / 3, first, count, &a, &b);
    *start = 3 * a;
    *n = 3 * (b - a);
}

void hs_view_range(const hs_faces *f, int turned, int first, int count, const hs_vertex **verts, int *n)
{
    int a, b;
    if (turned || f->v0 == f->v) {
        src_range(f->src_first, f->count / 3, first, count, &a, &b);
        *verts = f->v + 3 * a;
    } else {
        src_range(f->src_first0, f->count0 / 3, first, count, &a, &b);
        *verts = f->v0 + 3 * a;
    }
    *n = 3 * (b - a);
}

void hs_free(hs_faces *f)
{
    if (f->v0 != f->v)
        free(f->v0), free(f->src_first0);
    free(f->v), free(f->cs), free(f->src_first), free(f->shows), free(f->of0), free(f->turned), free(f->hidden);
    free(f->base);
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
    if (!strcmp(tok[0], "base") || !strcmp(tok[0], "foot")) { /* ticket 48: base X Z STEP, a cut of a floating
                                                                    map's base; ticket 60: foot X Z STEP */
        e->kind = tok[0][0] == 'b' ? HS_BASE : HS_FOOT, e->axis = 1;
        return nt == 4 && read_int(tok[1], &e->s) && read_int(tok[2], &e->k) && read_int(tok[3], &e->src_k);
    }
    if (nt < 5 || !read_face(tok[0], &e->axis, &sign) || !read_num(tok[1], &e->plane) ||
        !read_int(tok[2], &e->s) || !read_int(tok[3], &e->k))
        return 0;
    e->front = sign > 0; /* ticket 48: +x, +z: a front face of a floating map's base */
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
    if (e->kind == HS_BASE || e->kind == HS_FOOT) /* tickets 48, 60 */
        return snprintf(buf, (size_t)size, "%s %d %d %d", e->kind == HS_BASE ? "base" : "foot", e->s, e->k, e->src_k);
    char f = e->front ? '+' : '-';
    if (e->kind == HS_SRC_SIDE) {
        put_num(b, sizeof b, e->src_plane);
        n = snprintf(buf, (size_t)size, "%c%c %s %d %d side %c%c %s %d %d", f, e->axis ? 'z' : 'x', a, e->s, e->k,
                     e->src_sign > 0 ? '+' : '-', e->src_axis ? 'z' : 'x', b, e->src_s, e->src_k);
    } else if (e->kind == HS_SRC_TOP) {
        n = snprintf(buf, (size_t)size, "%c%c %s %d %d top %d %d", f, e->axis ? 'z' : 'x', a, e->s, e->k, e->src_s,
                     e->src_k);
    } else {
        for (int i = 0; i < 4; i++)
            put_num(r[i], sizeof r[i], e->rect[i]);
        n = snprintf(buf, (size_t)size, "%c%c %s %d %d rect %s %s %s %s", f, e->axis ? 'z' : 'x', a, e->s, e->k, r[0],
                     r[1], r[2], r[3]);
    }
    if (n > 0 && n < size && e->mirror)
        n += snprintf(buf + n, (size_t)(size - n), " m");
    if (n > 0 && n < size && (e->turns & 3))
        n += snprintf(buf + n, (size_t)(size - n), " r%d", e->turns & 3);
    return n;
}
