/* Walls and houses fade out of the way (ticket 67, ADR 0008; the user's picks
 * in ticket 69, "Ticket 67's spec").
 *
 * Pieces. Once per map, from its shape alone (fade_prepare, on the Hidden
 * Sides build worker): each cell's height is its uppermost top (the highest
 * up-facing face of the game's mesh over it). The height field is opened over
 * a 7 x 7 square (each cell's minimum over the square round it, then the
 * maximum of those). A cell standing 2 or more steps above its opened height
 * belongs to a Piece; side-touching such cells make one Piece. A Piece's fade
 * starts at the lowest top beside it outside it (inner cells take the lowest
 * of their Piece neighbours, ring by ring), rounded down to a whole step: its
 * faces above that height (a face belongs to the cell behind it) are the
 * Piece's, those below stay drawn as before. Nothing is set per map.
 *
 * What fades. Each frame of a turned view: every Piece one of whose faces lies
 * between the eye and the cursor's cell or a unit's cell (its top, or up a
 * unit's height above it), at least 2 steps above that cell's top, fades. The
 * test casts rays toward the eye through a grid of the faces the view draws
 * (the game's and the Hidden Sides), counting faces turned toward the eye, as
 * the game culls the rest. Plain terrain never fades. Each Piece fades in or
 * out over 0.2 s. At exactly 0 degrees (the game's own view) nothing fades;
 * heading back to 0 the Pieces fade out on the way.
 *
 * The hold (ticket 76, checked offline on every map in ticket 74). A Piece
 * that stops hiding keeps fading until the view has turned 10 degrees past
 * the angle where it last hid the cursor or a unit, either way round, so a
 * turn doesn't make it blink (fade, come back, fade within a few degrees).
 * Only a turn holds: when the cursor or a unit moves, the holds are dropped
 * and the rule decides afresh, as without them; at 0 nothing fades.
 *
 * How. A faded Piece is drawn at alpha 0.5 after the rest of the map, with the
 * game's own render commands (ticket 66): flags pushed, 0x80 on (blending),
 * 0x01 off (no depth writes), Color (1, 1, 1, a), the faces, Color (1, 1, 1,
 * 1), flags popped. Flag 0x02, the depth test, stays as the map set it (on), so
 * solid map in front of a faded Piece hides it (ticket 73). Units draw after
 * the map, so with no depth written they show whole over it. Render flags
 * (command 0x2d, settled in the game in ticket 73): 0x01 depth writes, 0x02
 * the depth test, 0x80 blending; docs/camera-code.md. One layer: only the faces nearest the eye among the
 * faded ones are drawn (a coarse depth raster along the view, rebuilt when the
 * view or the set changes), so 0.5 means what it says. While a Piece fades it
 * is closed where its fade starts by a cap: its tops laid flat at that height,
 * drawn opaque in one dark tone. The cap also closes the Piece's sides where it
 * meets ground that stays solid above its fade start (ticket 76's side caps):
 * for each Piece cell and side neighbour solid higher than the cell's fade
 * start (outside the Piece: the neighbour's top; in it: the neighbour's own
 * fade start), a dark wall on the shared cell edge from the fade start up to
 * that height (no higher than the cell's own top), facing into the cell. The
 * map has no face there (the two columns touch), so without it a faded Piece
 * opens a window into the ground and the backdrop shows.
 *
 * Figures. Every unit that something still hides after the fade (terrain, or
 * the part of a Piece below its fade) is drawn a second time right after
 * itself in the draw list, without the depth test, at alpha 0.35: at every
 * angle, 0 degrees included. The draw list calls 0x3a25f0 for each object
 * (rcx = the command context, rdx = its entry: the object, then the offset
 * vector); the mod hooks it and calls it again for those units between the
 * same kind of state commands. The unit's draw sets its own depth state
 * (record 0x1f, the depth compare: 2, less; 0x2d 0x02 on, the depth test), so
 * flags set before it can't turn the test off: the mod edits the records the
 * second draw has just written (0x02 left off, compare 8, always; no depth
 * writes) and puts the compare back after.
 *
 * Where the game keeps the cursor and the units: the battle object, a pointer
 * at +0x1b0 of the global the getter at 0x345180 loads (0xd6ab80); the
 * cursor's cell at battle +0x1cc0 (x, z as shorts), the draw-list manager at
 * battle +0x1b40 (docs/camera-code.md). A unit (vtable 0x687e58) has its tile
 * at +0x14 and its position at +0x20.
 *
 * Analysis switch: the struct after the marker TORFC-FADE-SWCH;
 * tools/memscan/fade.py reads and sets it in the running game. No Direct3D 11
 * call (ADR 0003); nothing of the game's data is written.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "fade.h"
#include "hook.h"
#include "log.h"
#include "yaw.h"

#define STEP 0.40824829f /* one height step, world units */
#define UNIT_H 1.4f      /* a unit's height */
#define OPEN_R 3         /* the opening's square: 7 x 7 cells */
#define PIECE_STEPS 2.0f /* a Piece's cells stand this far above their opening */
#define HIDE_STEPS 2.0f  /* a face hides a cell when this far above its top */
#define MAX_UNITS 64
#define LAYER_CELL 0.1f /* the one-layer raster's cell, world units across the view */
#define LAYER_EPS 0.03f
#define CAP_COLOUR 0xff585858u /* the vertex colour of a cap: its Piece's top texel, darkened (BGRA, 0x80 = 1) */
#define FADE_STATS 2           /* the Pieces fading, as bits: the first 64 (analysis) */

static volatile struct {
    char marker[16];
    int32_t on;           /* 1 the rule; 0 nothing fades and no Figures (before/after captures) */
    float alpha;          /* a faded Piece's alpha */
    float figure_alpha;   /* a Figure's */
    float seconds;        /* how long a Piece takes to fade in or out */
    int32_t figures;      /* 1 Figures drawn */
    int32_t one_layer;    /* 1 only the nearest faded faces drawn */
    int32_t at_zero;      /* analysis: 1 Pieces fade at 0 degrees too */
    uint32_t fig_on;      /* render flags set for a Figure */
    uint32_t fig_off;     /* and cleared (0x02, no depth test, also makes its depth compare "always") */
    uint32_t piece_on;    /* render flags set for the faded Pieces: 0x80 blending */
    uint32_t piece_off;   /* and cleared: 0x01 depth writes (0x02 would take the depth test away, ticket 73) */
    float hold;           /* degrees of view turn a Piece keeps fading after it last hid (ticket 76); 0 none */
    int32_t side_caps;    /* 1 the caps close the faded Pieces' sides too (ticket 76) */
    /* written */
    uint32_t frames, pieces, fading, held, faded_tris, dropped_tris, figures_drawn, units;
    uint32_t fading_set[FADE_STATS]; /* the Pieces fading (k > 0), Piece p at bit p % 32 of word p / 32 */
    int32_t cursor[2];
    float ms, ms_max; /* the last frame's decision, and the most since the map loaded */
    float offset[2];  /* a unit's position minus its tile */
    float fig_rgb[3]; /* a Figure's colour (analysis: a tint shows which units are Figures) */
    int32_t fig_cells[8][2]; /* written: the first Figures' cells */
    float fig_why[8][6];     /* written: for each, its height, its cell's top, and the face in front: ref, cell x, z, y */
} sw = {"TORFC-FADE-SWCH", 1, 0.5f, 0.35f, 0.2f, 1, 1, 0, 0x80, 0x03, 0x80, 0x01, 10.0f, 1, 0, 0, 0, 0, 0, 0, 0, 0,
        {0, 0}, {-1, -1}, 0, 0, {0.5f, 0.5f}, {1, 1, 1}, {{0}}, {{0}}};

/* The getter 0x345180: lea rcx, [global]; jmp; then the next function. */
static const char BATTLE_PATTERN[] =
    "48 8D 0D ?? ?? ?? ?? E9 ?? ?? ?? ?? CC CC CC CC 48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 40 48 63 DA 48 8B "
    "F9 48 8D 54 24 20";
#define BATTLE_AT 0x1b0
#define BATTLE_CURSOR 0x1cc0
#define BATTLE_MANAGER 0x1b40
/* The unit constructor 0x33d4c0: lea rax, [vtable] at +0x2f. */
static const char UNIT_CTOR_PATTERN[] =
    "48 89 4C 24 08 57 41 56 41 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 58 48 89 6C 24 60 48 89 74 "
    "24 68 48 8B D9 E8 ?? ?? ?? ?? 90 48 8D 05 ?? ?? ?? ?? 48 89 03 45 33 F6 4C 89 B3 20 01 00 00";
#define UNIT_CTOR_LEA 0x2f
/* The draw list's callback 0x3a25f0: mov r9, rcx; lea r8, [rdx+0x10]; ... jmp [rax+0x48]. */
static const char LIST_DRAW_PATTERN[] =
    "4C 8B C9 4C 8D 42 10 48 8B 0A 49 8B D1 48 8B 01 48 FF 60 48 CC CC CC CC CC CC CC CC CC CC CC CC";
#define LIST_DRAW_STOLEN 7
#define MANAGER_COUNT 0x7c0
#define MANAGER_MAX (MANAGER_COUNT / 8)
#define OBJECT_ACTIVE 0x10
#define UNIT_TILE 0x14
#define UNIT_POS 0x20

static uint8_t *battle_global;
static const uint8_t *unit_vtable;
typedef void (*list_draw_fn)(void *cmd, uint8_t *entry);
static list_draw_fn list_draw;

/* Figures to draw this frame: unit objects. Render thread only. */
static const uint8_t *figure_obj[MAX_UNITS];
static int nfigures;
static ULONGLONG figures_at; /* when they were worked out: older than a few frames, none (the map is gone) */

typedef struct {
    const hs_vertex *mesh; /* geometry: the hook's copy of the game's mesh */
    const hs_faces *faces; /* the Hidden Sides; a turned view draws faces->v */
    int ntg, ntn;          /* game triangles, new triangles */
    float ws;              /* +1 if a triangle's winding turns along its outward normal */
    int gx0, gz0, gw, gd;  /* the cell grid */
    float *top;            /* per cell: world y of its uppermost top, -INFINITY if none */
    int *pid;              /* per cell: its Piece or -1 */
    float *lev;            /* per cell of a Piece: world y where its fade starts */
    int npieces;
    int *gcol, *ncol;     /* per triangle: the cell it belongs to, or -1 */
    int *gpiece, *npiece; /* per triangle: the Piece it fades with, or -1 */
    int *norder;          /* new triangles grouped: no Piece, then Piece 0, 1, ... */
    int *nstart;          /* npieces + 2: start of each group in norder */
    hs_vertex *nf;        /* the new faces in that order (colours refreshed when drawn) */
    hs_vertex *caps;      /* per Piece in turn, its cap triangles */
    int *cstart;          /* npieces + 1, in triangles */
    hs_vertex *sides;     /* per Piece in turn, its side caps' triangles (ticket 76) */
    int *sstart;          /* npieces + 1, in triangles */
    /* the ray grid, one cell a world unit: every triangle by the cells its footprint overlaps */
    float rx0, rz0, ytop;
    int rw, rd;
    int *rstart, *ridx;
    float *rtop; /* per grid cell: the highest point of its triangles */
    /* per frame */
    float *k;      /* per Piece: 0 solid .. 1 faded */
    uint8_t *want; /* per Piece: it should fade */
    uint8_t *was;  /* per Piece: k > 0 when the layer list was made */
    float *hid_at; /* per Piece: the view's angle (degrees) where it last hid the cursor or a unit */
    uint8_t *hid;  /* per Piece: hid_at holds (dropped when the cursor or a unit moves) */
    uint32_t who;  /* the cursor and the units the holds were made for */
    LONGLONG last;
    /* the draws' vertices: the renderer reads them when it plays the frame's commands, after the hook
       returns, so each draw has its own, sized once (never freed while the map is drawn) */
    hs_vertex *opaque; /* the game's triangles and the caps */
    hs_vertex *faded;  /* the faded Pieces' triangles */
    int *keep; /* faded triangles drawn (refs), by Piece */
    int nkeep, keepcap, keep_valid;
    float keep_eye[3];
    float *zb;
    size_t zbcap;
    int logged;
    uint32_t key; /* what the last decision was made from */
    int decided, nfig;
    const uint8_t *fig[MAX_UNITS];
} fade_map;

/* ---- the map's shape ---- */

static const hs_vertex *tri_of(const fade_map *F, int ref)
{
    return ref >= 0 ? &F->mesh[3 * ref] : &F->faces->v[3 * (-1 - ref)];
}

static void normal_of(const hs_vertex *v, float ws, float n[3])
{
    const float *a = v[0].pos, *b = v[1].pos, *c = v[2].pos;
    float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    n[0] = e1[1] * e2[2] - e1[2] * e2[1], n[1] = e1[2] * e2[0] - e1[0] * e2[2], n[2] = e1[0] * e2[1] - e1[1] * e2[0];
    float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    l = l > 1e-12f ? ws / l : 0.0f;
    n[0] *= l, n[1] *= l, n[2] *= l;
}

/* The cell a triangle belongs to: under its middle, a side face to the cell behind it. */
static int column_of(const fade_map *F, const hs_vertex *v, const float n[3])
{
    float cx = (v[0].pos[0] + v[1].pos[0] + v[2].pos[0]) / 3 - n[0] * 0.02f;
    float cz = (v[0].pos[2] + v[1].pos[2] + v[2].pos[2]) / 3 - n[2] * 0.02f;
    int x = (int)floorf(cx) - F->gx0, z = (int)floorf(cz) - F->gz0;
    return x >= 0 && z >= 0 && x < F->gw && z < F->gd ? z * F->gw + x : -1;
}

static float mid_y(const hs_vertex *v)
{
    return (v[0].pos[1] + v[1].pos[1] + v[2].pos[1]) / 3;
}

static void build_pieces(fade_map *F)
{
    int nc = F->gw * F->gd, W = F->gw, D = F->gd;
    float *ero = malloc(sizeof(float) * (size_t)nc), *open = malloc(sizeof(float) * (size_t)nc);
    int *stack = malloc(sizeof(int) * (size_t)nc);
    float *next = malloc(sizeof(float) * (size_t)nc);
    if (!ero || !open || !stack || !next)
        goto out;
    for (int c = 0; c < nc; c++) {
        ero[c] = INFINITY;
        if (F->top[c] == -INFINITY)
            continue;
        int x = c % W, z = c / W;
        for (int dz = -OPEN_R; dz <= OPEN_R; dz++)
            for (int dx = -OPEN_R; dx <= OPEN_R; dx++) {
                int X = x + dx, Z = z + dz;
                if (X >= 0 && Z >= 0 && X < W && Z < D && F->top[Z * W + X] != -INFINITY)
                    ero[c] = fminf(ero[c], F->top[Z * W + X]);
            }
    }
    for (int c = 0; c < nc; c++) {
        open[c] = -INFINITY;
        if (F->top[c] == -INFINITY)
            continue;
        int x = c % W, z = c / W;
        for (int dz = -OPEN_R; dz <= OPEN_R; dz++)
            for (int dx = -OPEN_R; dx <= OPEN_R; dx++) {
                int X = x + dx, Z = z + dz;
                if (X >= 0 && Z >= 0 && X < W && Z < D && F->top[Z * W + X] != -INFINITY)
                    open[c] = fmaxf(open[c], ero[Z * W + X]);
            }
    }
    static const int ddx[4] = {1, -1, 0, 0}, ddz[4] = {0, 0, 1, -1};
#define STANDS(c) (F->top[c] != -INFINITY && (F->top[c] - open[c]) / STEP >= PIECE_STEPS - 1e-3f)
    for (int c = 0; c < nc; c++)
        F->pid[c] = -1;
    for (int c = 0; c < nc; c++) {
        if (F->pid[c] >= 0 || !STANDS(c))
            continue;
        int sp = 0;
        stack[sp++] = c, F->pid[c] = F->npieces;
        while (sp) {
            int q = stack[--sp], x = q % W, z = q / W;
            for (int k = 0; k < 4; k++) {
                int X = x + ddx[k], Z = z + ddz[k];
                if (X < 0 || Z < 0 || X >= W || Z >= D)
                    continue;
                int n = Z * W + X;
                if (F->pid[n] < 0 && STANDS(n))
                    F->pid[n] = F->npieces, stack[sp++] = n;
            }
        }
        F->npieces++;
    }
#undef STANDS
    /* where each Piece cell's fade starts: the lowest top beside it outside its Piece; inner cells inward */
    for (int c = 0; c < nc; c++) {
        F->lev[c] = INFINITY;
        if (F->pid[c] < 0)
            continue;
        int x = c % W, z = c / W;
        for (int k = 0; k < 4; k++) {
            int X = x + ddx[k], Z = z + ddz[k];
            if (X < 0 || Z < 0 || X >= W || Z >= D)
                continue;
            int n = Z * W + X;
            if (F->top[n] != -INFINITY && F->pid[n] != F->pid[c])
                F->lev[c] = fminf(F->lev[c], F->top[n]);
        }
    }
    for (int it = 0, ch = 1; ch && it < W + D; it++) {
        ch = 0;
        memcpy(next, F->lev, sizeof(float) * (size_t)nc);
        for (int c = 0; c < nc; c++) {
            if (F->pid[c] < 0 || F->lev[c] != INFINITY)
                continue;
            int x = c % W, z = c / W;
            for (int k = 0; k < 4; k++) {
                int X = x + ddx[k], Z = z + ddz[k];
                if (X >= 0 && Z >= 0 && X < W && Z < D && F->pid[Z * W + X] == F->pid[c] && F->lev[Z * W + X] != INFINITY)
                    next[c] = fminf(next[c], F->lev[Z * W + X]), ch = 1;
            }
        }
        memcpy(F->lev, next, sizeof(float) * (size_t)nc);
    }
    for (int c = 0; c < nc; c++)
        if (F->pid[c] >= 0)
            F->lev[c] = floorf((F->lev[c] != INFINITY ? F->lev[c] : open[c]) / STEP + 1e-3f) * STEP;
out:
    free(ero), free(open), free(stack), free(next);
}

/* Side caps (ticket 76): where a Piece cell meets a cell that stays solid above the cell's fade start
 * (outside the Piece: its top; a cell of the same Piece: its own fade start), a dark wall on the shared
 * edge from the fade start up to that height, no higher than the cell's own top, facing into the cell.
 * Its texel and colour are its Piece's cap's. Run twice: with out NULL it counts each Piece's triangles
 * into sstart[p + 1]; then, sstart summed, it fills out. Returns the triangles, or -1 out of memory. */
static int side_caps(fade_map *F, hs_vertex *out, const float (*texel)[2])
{
    static const int ddx[4] = {1, -1, 0, 0}, ddz[4] = {0, 0, 1, -1};
    int W = F->gw, D = F->gd, n = 0;
    int *fill = out ? calloc((size_t)F->npieces + 1, sizeof(int)) : NULL;
    if (out && !fill)
        return -1;
    for (int c = 0; c < W * D; c++) {
        int p = F->pid[c];
        if (p < 0)
            continue;
        int x = c % W, z = c / W;
        float h0 = F->lev[c];
        for (int k = 0; k < 4; k++) {
            int X = x + ddx[k], Z = z + ddz[k];
            if (X < 0 || Z < 0 || X >= W || Z >= D)
                continue;
            int nb = Z * W + X;
            if (F->top[nb] == -INFINITY)
                continue;
            float h1 = fminf(F->pid[nb] == p ? F->lev[nb] : F->top[nb], F->top[c]);
            if (h1 <= h0 + 1e-3f)
                continue;
            n += 2;
            if (!out) {
                F->sstart[p + 1] += 2;
                continue;
            }
            float wx = (float)(x + F->gx0), wz = (float)(z + F->gz0), ex0, ez0, ex1, ez1;
            if (ddx[k])
                ex0 = ex1 = wx + (ddx[k] > 0 ? 1.0f : 0.0f), ez0 = wz, ez1 = wz + 1;
            else
                ez0 = ez1 = wz + (ddz[k] > 0 ? 1.0f : 0.0f), ex0 = wx, ex1 = wx + 1;
            hs_vertex q[4];
            const float P[4][3] = {{ex0, h0, ez0}, {ex1, h0, ez1}, {ex1, h1, ez1}, {ex0, h1, ez0}};
            for (int i = 0; i < 4; i++) {
                memcpy(q[i].pos, P[i], sizeof P[i]);
                q[i].nrm[0] = (float)-ddx[k], q[i].nrm[1] = 0, q[i].nrm[2] = (float)-ddz[k];
                q[i].colour = CAP_COLOUR;
                q[i].uv[0] = texel[p][0], q[i].uv[1] = texel[p][1];
            }
            for (int t = 0; t < 2; t++) {
                hs_vertex *o = &out[3 * (F->sstart[p] + fill[p]++)];
                o[0] = q[0], o[1] = q[1 + t], o[2] = q[2 + t];
                float nr[3];
                normal_of(o, F->ws, nr);
                if (nr[0] * (float)-ddx[k] + nr[2] * (float)-ddz[k] < 0) /* turned toward the Piece cell */
                    o[1] = q[2 + t], o[2] = q[1 + t];
            }
        }
    }
    free(fill);
    return n;
}

static int grid_build(fade_map *F)
{
    int tot = F->ntg + F->ntn;
    float x0 = INFINITY, z0 = INFINITY, x1 = -INFINITY, z1 = -INFINITY;
    F->ytop = -INFINITY;
    for (int r = 0; r < tot; r++) {
        const hs_vertex *v = tri_of(F, r < F->ntg ? r : -1 - (r - F->ntg));
        for (int j = 0; j < 3; j++)
            x0 = fminf(x0, v[j].pos[0]), x1 = fmaxf(x1, v[j].pos[0]), z0 = fminf(z0, v[j].pos[2]),
            z1 = fmaxf(z1, v[j].pos[2]), F->ytop = fmaxf(F->ytop, v[j].pos[1]);
    }
    if (!(x1 >= x0) || !(z1 >= z0) || x1 - x0 > 4096 || z1 - z0 > 4096)
        return 0;
    F->rx0 = floorf(x0) - 1, F->rz0 = floorf(z0) - 1;
    F->rw = (int)(x1 - F->rx0) + 2, F->rd = (int)(z1 - F->rz0) + 2;
    int nc = F->rw * F->rd;
    F->rstart = calloc((size_t)nc + 1, sizeof(int));
    F->rtop = malloc(sizeof(float) * (size_t)nc);
    int *fill = calloc((size_t)nc + 1, sizeof(int));
    if (!F->rstart || !F->rtop || !fill) {
        free(fill);
        return 0;
    }
    for (int i = 0; i < nc; i++)
        F->rtop[i] = -INFINITY;
    for (int pass = 0; pass < 2; pass++) {
        for (int r = 0; r < tot; r++) {
            int ref = r < F->ntg ? r : -1 - (r - F->ntg);
            const hs_vertex *v = tri_of(F, ref);
            float a0 = fminf(v[0].pos[0], fminf(v[1].pos[0], v[2].pos[0])), a1 = fmaxf(v[0].pos[0], fmaxf(v[1].pos[0], v[2].pos[0]));
            float b0 = fminf(v[0].pos[2], fminf(v[1].pos[2], v[2].pos[2])), b1 = fmaxf(v[0].pos[2], fmaxf(v[1].pos[2], v[2].pos[2]));
            float yt = fmaxf(v[0].pos[1], fmaxf(v[1].pos[1], v[2].pos[1]));
            int cx0 = (int)floorf(a0 - F->rx0 - 1e-3f), cx1 = (int)floorf(a1 - F->rx0 + 1e-3f);
            int cz0 = (int)floorf(b0 - F->rz0 - 1e-3f), cz1 = (int)floorf(b1 - F->rz0 + 1e-3f);
            for (int z = cz0 < 0 ? 0 : cz0; z <= cz1 && z < F->rd; z++)
                for (int x = cx0 < 0 ? 0 : cx0; x <= cx1 && x < F->rw; x++) {
                    int c = z * F->rw + x;
                    if (!pass) {
                        F->rstart[c + 1]++;
                        F->rtop[c] = fmaxf(F->rtop[c], yt);
                    } else {
                        F->ridx[F->rstart[c] + fill[c]++] = ref;
                    }
                }
        }
        if (!pass) {
            for (int i = 0; i < nc; i++)
                F->rstart[i + 1] += F->rstart[i];
            if (!(F->ridx = malloc(sizeof(int) * (size_t)(F->rstart[nc] + 1)))) {
                free(fill);
                return 0;
            }
        }
    }
    free(fill);
    return 1;
}

void fade_free(void *fade)
{
    fade_map *F = fade;
    if (!F)
        return;
    free(F->top), free(F->pid), free(F->lev), free(F->gcol), free(F->ncol), free(F->gpiece), free(F->npiece);
    free(F->norder), free(F->nstart), free(F->nf), free(F->caps), free(F->cstart), free(F->sides), free(F->sstart);
    free(F->rstart), free(F->ridx), free(F->rtop), free(F->k), free(F->want), free(F->was), free(F->hid_at), free(F->hid);
    free(F->opaque), free(F->faded), free(F->keep), free(F->zb);
    free(F);
}

void *fade_prepare(const hs_vertex *mesh, int count, const hs_faces *faces)
{
    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    fade_map *F = calloc(1, sizeof *F);
    if (!F)
        return NULL;
    F->mesh = mesh, F->faces = faces, F->ntg = count / 3, F->ntn = faces->count / 3;
    /* winding against the stored normals: the game culls by winding */
    int wind = 0;
    for (int t = 0; t < F->ntg; t++) {
        float n[3];
        normal_of(&mesh[3 * t], 1.0f, n);
        wind += n[0] * mesh[3 * t].nrm[0] + n[1] * mesh[3 * t].nrm[1] + n[2] * mesh[3 * t].nrm[2] > 0 ? 1 : -1;
    }
    F->ws = wind >= 0 ? 1.0f : -1.0f;
    float x0 = INFINITY, z0 = INFINITY, x1 = -INFINITY, z1 = -INFINITY;
    for (int i = 0; i < count; i++)
        x0 = fminf(x0, mesh[i].pos[0]), x1 = fmaxf(x1, mesh[i].pos[0]), z0 = fminf(z0, mesh[i].pos[2]),
        z1 = fmaxf(z1, mesh[i].pos[2]);
    if (!(x1 > x0) || !(z1 > z0) || x1 - x0 > 1024 || z1 - z0 > 1024)
        goto fail;
    F->gx0 = (int)floorf(x0 + 1e-3f), F->gz0 = (int)floorf(z0 + 1e-3f);
    F->gw = (int)ceilf(x1 - 1e-3f) - F->gx0, F->gd = (int)ceilf(z1 - 1e-3f) - F->gz0;
    int nc = F->gw * F->gd;
    F->top = malloc(sizeof(float) * (size_t)nc), F->pid = malloc(sizeof(int) * (size_t)nc);
    F->lev = malloc(sizeof(float) * (size_t)nc);
    F->gcol = malloc(sizeof(int) * (size_t)(F->ntg + 1)), F->gpiece = malloc(sizeof(int) * (size_t)(F->ntg + 1));
    F->ncol = malloc(sizeof(int) * (size_t)(F->ntn + 1)), F->npiece = malloc(sizeof(int) * (size_t)(F->ntn + 1));
    if (!F->top || !F->pid || !F->lev || !F->gcol || !F->gpiece || !F->ncol || !F->npiece)
        goto fail;
    for (int c = 0; c < nc; c++)
        F->top[c] = -INFINITY;
    for (int t = 0; t < F->ntg; t++) {
        float n[3];
        normal_of(&mesh[3 * t], F->ws, n);
        F->gcol[t] = column_of(F, &mesh[3 * t], n);
        if (n[1] > 0.5f && F->gcol[t] >= 0)
            F->top[F->gcol[t]] = fmaxf(F->top[F->gcol[t]], mid_y(&mesh[3 * t]));
    }
    for (int t = 0; t < F->ntn; t++) {
        float n[3];
        normal_of(&faces->v[3 * t], F->ws, n);
        F->ncol[t] = column_of(F, &faces->v[3 * t], n);
    }
    build_pieces(F);
    for (int t = 0; t < F->ntg; t++) {
        int c = F->gcol[t];
        F->gpiece[t] = c >= 0 && F->pid[c] >= 0 && mid_y(&mesh[3 * t]) > F->lev[c] + 1e-3f ? F->pid[c] : -1;
    }
    for (int t = 0; t < F->ntn; t++) {
        int c = F->ncol[t];
        F->npiece[t] = c >= 0 && F->pid[c] >= 0 && mid_y(&faces->v[3 * t]) > F->lev[c] + 1e-3f ? F->pid[c] : -1;
    }
    int np = F->npieces;
    F->k = calloc((size_t)np + 1, sizeof(float)), F->want = calloc((size_t)np + 1, 1), F->was = calloc((size_t)np + 1, 1);
    F->hid_at = calloc((size_t)np + 1, sizeof(float)), F->hid = calloc((size_t)np + 1, 1);
    F->nstart = calloc((size_t)np + 2, sizeof(int)), F->cstart = calloc((size_t)np + 2, sizeof(int));
    F->norder = malloc(sizeof(int) * (size_t)(F->ntn + 1));
    F->nf = malloc(sizeof(hs_vertex) * (size_t)(3 * F->ntn + 3));
    if (!F->k || !F->want || !F->was || !F->hid_at || !F->hid || !F->nstart || !F->cstart || !F->norder || !F->nf)
        goto fail;
    /* the new faces by group: no Piece first, then each Piece */
    for (int t = 0; t < F->ntn; t++)
        F->nstart[F->npiece[t] + 2]++;
    for (int g = 0; g < np + 1; g++)
        F->nstart[g + 1] += F->nstart[g];
    {
        int *fill = calloc((size_t)np + 2, sizeof(int));
        if (!fill)
            goto fail;
        for (int t = 0; t < F->ntn; t++) {
            int g = F->npiece[t] + 1, at = F->nstart[g] + fill[g]++;
            F->norder[at] = t;
            memcpy(&F->nf[3 * at], &faces->v[3 * t], 3 * sizeof(hs_vertex));
        }
        free(fill);
    }
    /* caps: each Piece's tops laid flat where its fade starts, one texel, dark */
    int ncaps = 0;
    for (int t = 0; t < F->ntg; t++) {
        float n[3];
        normal_of(&mesh[3 * t], F->ws, n);
        if (F->gpiece[t] >= 0 && n[1] > 0.5f)
            F->cstart[F->gpiece[t] + 1]++, ncaps++;
    }
    for (int p = 0; p < np; p++)
        F->cstart[p + 1] += F->cstart[p];
    if (!(F->caps = malloc(sizeof(hs_vertex) * (size_t)(3 * ncaps + 3))))
        goto fail;
    {
        int *fill = calloc((size_t)np + 1, sizeof(int));
        if (!fill)
            goto fail;
        for (int t = 0; t < F->ntg; t++) {
            float n[3];
            normal_of(&mesh[3 * t], F->ws, n);
            int p = F->gpiece[t];
            if (p < 0 || n[1] <= 0.5f)
                continue;
            hs_vertex *o = &F->caps[3 * (F->cstart[p] + fill[p]++)];
            for (int j = 0; j < 3; j++) {
                o[j] = mesh[3 * t + j];
                o[j].pos[1] = F->lev[F->gcol[t]];
                o[j].nrm[0] = 0, o[j].nrm[1] = 1, o[j].nrm[2] = 0;
                o[j].colour = CAP_COLOUR;
            }
        }
        /* one texel a Piece: the middle of its first top's tile, so the cap is flat */
        for (int p = 0; p < np; p++) {
            if (F->cstart[p + 1] == F->cstart[p])
                continue;
            const hs_vertex *v = &F->caps[3 * F->cstart[p]];
            float u = (v[0].uv[0] + v[1].uv[0] + v[2].uv[0]) / 3, w = (v[0].uv[1] + v[1].uv[1] + v[2].uv[1]) / 3;
            for (int i = 3 * F->cstart[p]; i < 3 * F->cstart[p + 1]; i++)
                F->caps[i].uv[0] = u, F->caps[i].uv[1] = w;
        }
        free(fill);
    }
    /* side caps, by Piece, each with its cap's texel (a Piece with no cap: its first triangle's middle) */
    int nsides = 0;
    {
        float(*texel)[2] = calloc((size_t)np + 1, sizeof *texel);
        F->sstart = calloc((size_t)np + 2, sizeof(int));
        if (!texel || !F->sstart) {
            free(texel);
            goto fail;
        }
        for (int t = F->ntg - 1; t >= 0; t--) {
            int p = F->gpiece[t];
            if (p >= 0)
                for (int j = 0; j < 2; j++)
                    texel[p][j] = (mesh[3 * t].uv[j] + mesh[3 * t + 1].uv[j] + mesh[3 * t + 2].uv[j]) / 3;
        }
        for (int p = 0; p < np; p++)
            if (F->cstart[p + 1] > F->cstart[p])
                texel[p][0] = F->caps[3 * F->cstart[p]].uv[0], texel[p][1] = F->caps[3 * F->cstart[p]].uv[1];
        nsides = side_caps(F, NULL, texel);
        for (int p = 0; p < np; p++)
            F->sstart[p + 1] += F->sstart[p];
        F->sides = malloc(sizeof(hs_vertex) * (size_t)(3 * nsides + 3));
        if (!F->sides || side_caps(F, F->sides, texel) < 0) {
            free(texel);
            goto fail;
        }
        free(texel);
    }
    if (!grid_build(F))
        goto fail;
    int ptris = 0;
    for (int t = 0; t < F->ntg; t++)
        ptris += F->gpiece[t] >= 0;
    for (int t = 0; t < F->ntn; t++)
        ptris += F->npiece[t] >= 0;
    F->opaque = malloc(sizeof(hs_vertex) * (size_t)(count + 3 * ncaps + 3 * nsides + 3));
    F->faded = malloc(sizeof(hs_vertex) * (size_t)(3 * ptris + 3));
    if (!F->opaque || !F->faded)
        goto fail;
    QueryPerformanceCounter(&t1);
    int pc = 0;
    for (int c = 0; c < nc; c++)
        pc += F->pid[c] >= 0;
    log_line("fade: %d Pieces on %d of the map's %d x %d cells (%d triangles fade with them, %d caps, %d side caps); "
             "%.1f ms on the worker thread",
             np, pc, F->gw, F->gd, ptris, ncaps, nsides, 1000.0 * (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart);
    return F;
fail:
    log_line("fade: out of memory, or a map of an odd shape: nothing fades on it");
    fade_free(F);
    return NULL;
}

/* ---- rays toward the eye ---- */

typedef int (*hit_fn)(fade_map *F, void *ctx, int ref, float y);

/* Calls fn for each face turned toward d that the ray from p along d crosses
 * (hits a little past p), until fn returns nonzero. turned: the faces a turned
 * view draws, else the Default View's. */
static void ray_walk(fade_map *F, const float p[3], const float d[3], int turned, hit_fn fn, void *ctx)
{
    float fx = p[0] - F->rx0, fz = p[2] - F->rz0;
    int cx = (int)floorf(fx), cz = (int)floorf(fz);
    int sx = d[0] > 0 ? 1 : -1, sz = d[2] > 0 ? 1 : -1;
    float ax = fabsf(d[0]), az = fabsf(d[2]);
    float tx = ax > 1e-9f ? ((sx > 0 ? (float)(cx + 1) - fx : fx - (float)cx) / ax) : INFINITY;
    float tz = az > 1e-9f ? ((sz > 0 ? (float)(cz + 1) - fz : fz - (float)cz) / az) : INFINITY;
    float dx = ax > 1e-9f ? 1.0f / ax : INFINITY, dz = az > 1e-9f ? 1.0f / az : INFINITY, t = 0;
    const hs_faces *hf = F->faces;
    for (int steps = 0; steps < 8192; steps++) {
        float y_in = p[1] + d[1] * t;
        if (y_in > F->ytop + 0.1f && d[1] >= 0)
            return;
        if (cx >= 0 && cz >= 0 && cx < F->rw && cz < F->rd) {
            int cell = cz * F->rw + cx;
            if (!(d[1] > 0 && y_in > F->rtop[cell] + 1e-3f))
                for (int i = F->rstart[cell]; i < F->rstart[cell + 1]; i++) {
                    int ref = F->ridx[i];
                    if (ref >= 0 ? turned && hf->hidden && hf->hidden[ref] : !turned && hf->turned && hf->turned[-1 - ref])
                        continue;
                    const hs_vertex *v = tri_of(F, ref);
                    const float *a = v[0].pos, *b = v[1].pos, *c = v[2].pos;
                    float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                    float h[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
                    float det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
                    if (F->ws * det > -1e-9f) /* turned away from the eye (culled), or edge on */
                        continue;
                    float inv = 1.0f / det, s[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
                    float u = inv * (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]);
                    if (u < 0.0f || u > 1.0f)
                        continue;
                    float q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
                    float w = inv * (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]);
                    if (w < 0.0f || u + w > 1.0f)
                        continue;
                    float th = inv * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]);
                    if (th > 0.05f && fn(F, ctx, ref, p[1] + d[1] * th))
                        return;
                }
        } else if ((cx < 0 && sx < 0) || (cz < 0 && sz < 0) || (cx >= F->rw && sx > 0) || (cz >= F->rd && sz > 0)) {
            return;
        }
        if (tx < tz)
            t = tx, tx += dx, cx += sx;
        else
            t = tz, tz += dz, cz += sz;
        if (!isfinite(t) || t > 1e4f)
            return;
    }
}

static int col_of_ref(const fade_map *F, int ref)
{
    return ref >= 0 ? F->gcol[ref] : F->ncol[-1 - ref];
}

static int piece_of_ref(const fade_map *F, int ref)
{
    return ref >= 0 ? F->gpiece[ref] : F->npiece[-1 - ref];
}

typedef struct {
    int cell;
    float floor; /* a face this high or more hides */
    int hit;
    int ref; /* the face that hid it */
    float y;
} hide_ctx;

/* What fades: a Piece's face at least HIDE_STEPS above the cell's top. */
static int hide_hit(fade_map *F, void *ctx, int ref, float y)
{
    hide_ctx *h = ctx;
    if (y < h->floor || col_of_ref(F, ref) == h->cell)
        return 0;
    int p = piece_of_ref(F, ref);
    if (p >= 0)
        F->want[p] = 1;
    return 0;
}

/* A Figure: anything not fading in front of the unit. */
static int figure_hit(fade_map *F, void *ctx, int ref, float y)
{
    (void)y;
    hide_ctx *h = ctx;
    if (col_of_ref(F, ref) == h->cell)
        return 0;
    int p = piece_of_ref(F, ref);
    if (p >= 0 && F->want[p])
        return 0;
    h->hit = 1, h->ref = ref, h->y = y;
    return 1;
}

static int cell_at(const fade_map *F, float x, float z)
{
    int cx = (int)floorf(x) - F->gx0, cz = (int)floorf(z) - F->gz0;
    return cx >= 0 && cz >= 0 && cx < F->gw && cz < F->gd ? cz * F->gw + cx : -1;
}

/* The Pieces hiding the cell under (x, z): its top, or with own (a unit) height y. */
static void mark_hiders(fade_map *F, float x, float z, float y, int own, const float d[3])
{
    int c = cell_at(F, x, z);
    if (c < 0)
        return;
    float T = own || F->top[c] == -INFINITY ? y : F->top[c];
    float mx = (float)(c % F->gw + F->gx0) + 0.5f, mz = (float)(c / F->gw + F->gz0) + 0.5f;
    hide_ctx h = {c, T + HIDE_STEPS * STEP - 1e-3f, 0, 0, 0};
    static const float off[5][2] = {{0, 0}, {-0.3f, -0.3f}, {0.3f, -0.3f}, {-0.3f, 0.3f}, {0.3f, 0.3f}};
    for (int i = 0; i < 5; i++) {
        float p[3] = {mx + off[i][0], T + 0.02f, mz + off[i][1]};
        ray_walk(F, p, d, 1, hide_hit, &h);
    }
    for (int k = 1; k <= 4; k++) {
        float p[3] = {mx, T + UNIT_H * (float)k / 4, mz};
        ray_walk(F, p, d, 1, hide_hit, &h);
    }
}

/* Whether something not fading hides a unit at pos (where it stands: its cell's highest top may be
 * above it, as on a bridge), from its waist up: a ledge a step higher in front of its feet doesn't,
 * as in the game a sprite's feet show over it. */
static int still_hidden(fade_map *F, const float pos[3], const float d[3], int turned, volatile float *dbg)
{
    int c = cell_at(F, pos[0], pos[2]);
    float T = pos[1];
    float hl = sqrtf(d[0] * d[0] + d[2] * d[2]);
    float ox = hl > 1e-6f ? 0.35f * d[0] / hl : 0, oz = hl > 1e-6f ? 0.35f * d[2] / hl : 0;
    hide_ctx h = {c, 0, 0, 0, 0};
    static const float up[4] = {0.5f, 0.8f, 1.1f, 1.35f};
    for (int i = 0; i < 4 && !h.hit; i++) {
        float p[3] = {pos[0] + ox, T + up[i], pos[2] + oz};
        ray_walk(F, p, d, turned, figure_hit, &h);
    }
    if (h.hit && dbg) {
        int hc = col_of_ref(F, h.ref);
        dbg[0] = pos[1], dbg[1] = T, dbg[2] = (float)h.ref, dbg[3] = hc >= 0 ? (float)(hc % F->gw + F->gx0) : -1;
        dbg[4] = hc >= 0 ? (float)(hc / F->gw + F->gz0) : -1, dbg[5] = h.y;
    }
    return h.hit;
}

/* ---- the cursor and the units ---- */

static int readable(const void *p, size_t n)
{
    MEMORY_BASIC_INFORMATION mi;
    if (!p || !VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
        return 0;
    return (const uint8_t *)p + n <= (const uint8_t *)mi.BaseAddress + mi.RegionSize;
}

typedef struct {
    const uint8_t *obj;
    float pos[3];
} unit_at;

/* The battle's units and its cursor cell (cursor[0] < -9999 if none). */
static int battle_state(unit_at *units, int *cursor)
{
    cursor[0] = cursor[1] = -10000;
    if (!battle_global || !unit_vtable)
        return 0;
    const uint8_t *battle = *(const uint8_t *const *)(battle_global + BATTLE_AT);
    if (!readable(battle, BATTLE_CURSOR + 4))
        return 0;
    cursor[0] = *(const int16_t *)(battle + BATTLE_CURSOR), cursor[1] = *(const int16_t *)(battle + BATTLE_CURSOR + 2);
    const uint8_t *man = *(const uint8_t *const *)(battle + BATTLE_MANAGER);
    if (!readable(man, MANAGER_COUNT + 4))
        return 0;
    unsigned n = *(const unsigned *)(man + MANAGER_COUNT);
    int nu = 0;
    for (unsigned i = 0; i < n && i < MANAGER_MAX && nu < MAX_UNITS; i++) {
        const uint8_t *o = ((const uint8_t *const *)man)[i];
        if (!o || *(const uint8_t *const *)o != unit_vtable || !o[OBJECT_ACTIVE])
            continue;
        units[nu].obj = o;
        memcpy(units[nu].pos, o + UNIT_POS, sizeof units[nu].pos);
        float fx = units[nu].pos[0] - (float)*(const int16_t *)(o + UNIT_TILE);
        float fz = units[nu].pos[2] - (float)*(const int16_t *)(o + UNIT_TILE + 2);
        if (fabsf(fx - 0.5f) < 0.02f && fabsf(fz - 0.5f) < 0.02f) /* a unit at rest on its cell */
            sw.offset[0] = fx, sw.offset[1] = fz;
        nu++;
    }
    return nu;
}

/* ---- once a frame ---- */

static void frame(fade_map *F, int turned)
{
    LARGE_INTEGER now, fq, t1;
    QueryPerformanceFrequency(&fq);
    QueryPerformanceCounter(&now);
    float dt = F->last ? (float)(now.QuadPart - F->last) / (float)fq.QuadPart : 0.0f;
    F->last = now.QuadPart;
    dt = fminf(fmaxf(dt, 0.0f), 0.1f);
    sw.frames++;
    sw.pieces = (uint32_t)F->npieces;

    float d[3];
    unit_at units[MAX_UNITS];
    int cursor[2];
    nfigures = 0;
    int nu = battle_state(units, cursor);
    sw.units = (uint32_t)nu, sw.cursor[0] = cursor[0], sw.cursor[1] = cursor[1];
    int have_eye = yaw_frame_to_eye(d);
    int rule = sw.on && have_eye && (sw.at_zero || (turned && !(yaw_animating() && yaw_target_degrees() == 0.0f)));
    /* the same view, cursor and units as last frame: the same decision. who: the cursor and the units */
    uint32_t who = 2166136261u;
    int32_t cur[2] = {cursor[0], cursor[1]};
    for (int i = 0; i < (int)sizeof cur; i++)
        who = (who ^ ((const uint8_t *)cur)[i]) * 16777619u;
    for (int u = 0; u < nu; u++) {
        uint8_t b[sizeof(void *) + sizeof units[u].pos];
        memcpy(b, &units[u].obj, sizeof(void *)), memcpy(b + sizeof(void *), units[u].pos, sizeof units[u].pos);
        for (int i = 0; i < (int)sizeof b; i++)
            who = (who ^ b[i]) * 16777619u;
    }
    uint32_t key = who;
    float in[5] = {d[0], d[1], d[2], (float)(rule | turned << 1 | sw.figures << 2), sw.hold};
    for (int i = 0; i < (int)sizeof in; i++)
        key = (key ^ ((const uint8_t *)in)[i]) * 16777619u;
    int same = have_eye && F->decided && key == F->key;
    F->key = key, F->decided = have_eye;
    if (same) {
        nfigures = F->nfig;
        memcpy(figure_obj, F->fig, sizeof(figure_obj[0]) * (size_t)nfigures);
    } else {
        memset(F->want, 0, (size_t)F->npieces + 1);
    }
    if (!same && rule && F->npieces) {
        if (cursor[0] > -10000)
            mark_hiders(F, (float)cursor[0] + sw.offset[0], (float)cursor[1] + sw.offset[1], 0.0f, 0, d);
        for (int u = 0; u < nu; u++)
            mark_hiders(F, units[u].pos[0], units[u].pos[2], units[u].pos[1], 1, d);
    }
    /* the hold: a Piece that hid at an angle keeps fading within sw.hold degrees of it, while only the view
       moves. A moved cursor or unit, or no rule (0 degrees, the way back to it), drops every hold. */
    if (!same) {
        if (!rule || who != F->who || sw.hold <= 0.0f)
            memset(F->hid, 0, (size_t)F->npieces + 1);
        F->who = who;
        int held = 0;
        float deg = yaw_view_degrees();
        for (int p = 0; rule && p < F->npieces; p++)
            if (F->want[p]) {
                F->hid[p] = 1, F->hid_at[p] = deg;
            } else if (F->hid[p]) {
                if (fabsf(remainderf(deg - F->hid_at[p], 360.0f)) <= sw.hold + 1e-3f)
                    F->want[p] = 1, held++;
                else
                    F->hid[p] = 0;
            }
        sw.held = (uint32_t)held;
    }
    if (!same && sw.on && have_eye && sw.figures)
        for (int u = 0; u < nu; u++)
            if (still_hidden(F, units[u].pos, d, turned, nfigures < 8 ? sw.fig_why[nfigures] : NULL)) {
                if (nfigures < 8)
                    sw.fig_cells[nfigures][0] = (int)floorf(units[u].pos[0]), sw.fig_cells[nfigures][1] = (int)floorf(units[u].pos[2]);
                figure_obj[nfigures++] = units[u].obj;
            }
    if (!same) {
        F->nfig = nfigures;
        memcpy(F->fig, figure_obj, sizeof(figure_obj[0]) * (size_t)nfigures);
    }
    sw.figures_drawn = (uint32_t)nfigures;
    figures_at = GetTickCount64();
    float step = sw.seconds > 0.0f ? dt / sw.seconds : 1.0f;
    int fading = 0;
    uint32_t set[FADE_STATS] = {0};
    for (int p = 0; p < F->npieces; p++) {
        F->k[p] = F->want[p] ? fminf(1.0f, F->k[p] + step) : fmaxf(0.0f, F->k[p] - step);
        if ((!turned && !sw.at_zero) || !sw.on)
            F->k[p] = 0.0f; /* at exactly 0 nothing fades */
        fading += F->k[p] > 0.0f;
        if (F->k[p] > 0.0f && p < 32 * FADE_STATS)
            set[p / 32] |= 1u << (p % 32);
    }
    memcpy((void *)sw.fading_set, set, sizeof set);
    if (fading != (int)sw.fading && F->logged < 40) {
        F->logged++;
        log_line("fade: %d Pieces fading at %.1f degrees (cursor (%d, %d), %d units, %d Figures)", fading,
                 (double)yaw_view_degrees(), cursor[0], cursor[1], nu, nfigures);
    }
    sw.fading = (uint32_t)fading;
    QueryPerformanceCounter(&t1);
    sw.ms = (float)(1000.0 * (double)(t1.QuadPart - now.QuadPart) / (double)fq.QuadPart);
    sw.ms_max = fmaxf(sw.ms_max, sw.ms);
}

/* ---- one layer ---- */

/* Rasterises triangle v (projected: x, y across the view, z toward the eye)
 * at the raster's cell centres: mode 0 keeps the nearest z, mode 1 says
 * whether the triangle is the nearest at one of them (or covers none). */
static int raster(float *zb, int W, int H, float x0, float y0, const float sx[3], const float sy[3], const float sz[3], int mode)
{
    float d = (sy[1] - sy[2]) * (sx[0] - sx[2]) + (sx[2] - sx[1]) * (sy[0] - sy[2]);
    if (fabsf(d) < 1e-12f)
        return mode;
    int i0 = (int)ceilf((fminf(sx[0], fminf(sx[1], sx[2])) - x0) / LAYER_CELL - 0.5f);
    int i1 = (int)floorf((fmaxf(sx[0], fmaxf(sx[1], sx[2])) - x0) / LAYER_CELL - 0.5f);
    int j0 = (int)ceilf((fminf(sy[0], fminf(sy[1], sy[2])) - y0) / LAYER_CELL - 0.5f);
    int j1 = (int)floorf((fmaxf(sy[0], fmaxf(sy[1], sy[2])) - y0) / LAYER_CELL - 0.5f);
    i0 = i0 < 0 ? 0 : i0, j0 = j0 < 0 ? 0 : j0, i1 = i1 >= W ? W - 1 : i1, j1 = j1 >= H ? H - 1 : j1;
    int covered = 0;
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) {
            float qx = x0 + ((float)i + 0.5f) * LAYER_CELL, qy = y0 + ((float)j + 0.5f) * LAYER_CELL;
            float b0 = ((sy[1] - sy[2]) * (qx - sx[2]) + (sx[2] - sx[1]) * (qy - sy[2])) / d;
            float b1 = ((sy[2] - sy[0]) * (qx - sx[2]) + (sx[0] - sx[2]) * (qy - sy[2])) / d;
            float b2 = 1 - b0 - b1;
            if (b0 < 0 || b1 < 0 || b2 < 0)
                continue;
            float z = b0 * sz[0] + b1 * sz[1] + b2 * sz[2];
            float *c = &zb[j * W + i];
            covered = 1;
            if (!mode)
                *c = fmaxf(*c, z);
            else if (z >= *c - LAYER_EPS)
                return 1;
        }
    return mode && !covered;
}

/* The faded triangles to draw, by Piece: those turned toward the eye, and with
 * one_layer only those nearest it somewhere. */
static void layer_list(fade_map *F, const float d[3])
{
    F->nkeep = 0;
    int need = 0;
    for (int p = 0; p < F->npieces; p++)
        if (F->k[p] > 0.0f)
            need += (F->nstart[p + 2] - F->nstart[p + 1]);
    for (int t = 0; t < F->ntg; t++)
        need += F->gpiece[t] >= 0 && F->k[F->gpiece[t]] > 0.0f;
    if (need > F->keepcap) {
        free(F->keep);
        F->keep = malloc(sizeof(int) * (size_t)need);
        F->keepcap = F->keep ? need : 0;
        if (!F->keep)
            return;
    }
    /* candidates by Piece: the game's, then the new faces */
    const hs_faces *hf = F->faces;
    for (int p = 0; p < F->npieces; p++) {
        if (F->k[p] <= 0.0f)
            continue;
        for (int t = 0; t < F->ntg; t++)
            if (F->gpiece[t] == p && !(hf->hidden && hf->hidden[t]))
                F->keep[F->nkeep++] = t;
        for (int i = F->nstart[p + 1]; i < F->nstart[p + 2]; i++)
            F->keep[F->nkeep++] = -1 - F->norder[i];
    }
    /* turned toward the eye only */
    int n = 0;
    for (int i = 0; i < F->nkeep; i++) {
        float nr[3];
        normal_of(tri_of(F, F->keep[i]), F->ws, nr);
        if (nr[0] * d[0] + nr[1] * d[1] + nr[2] * d[2] > 0.0f)
            F->keep[n++] = F->keep[i];
    }
    F->nkeep = n;
    sw.dropped_tris = 0;
    if (!sw.one_layer || n == 0)
        return;
    /* axes across the view */
    float hl = sqrtf(d[0] * d[0] + d[2] * d[2]);
    float r[3] = {hl > 1e-6f ? d[2] / hl : 1.0f, 0.0f, hl > 1e-6f ? -d[0] / hl : 0.0f};
    float u[3] = {d[1] * r[2] - d[2] * r[1], d[2] * r[0] - d[0] * r[2], d[0] * r[1] - d[1] * r[0]};
    float x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY;
    for (int i = 0; i < n; i++) {
        const hs_vertex *v = tri_of(F, F->keep[i]);
        for (int j = 0; j < 3; j++) {
            float sx = v[j].pos[0] * r[0] + v[j].pos[1] * r[1] + v[j].pos[2] * r[2];
            float sy = v[j].pos[0] * u[0] + v[j].pos[1] * u[1] + v[j].pos[2] * u[2];
            x0 = fminf(x0, sx), x1 = fmaxf(x1, sx), y0 = fminf(y0, sy), y1 = fmaxf(y1, sy);
        }
    }
    int W = (int)((x1 - x0) / LAYER_CELL) + 2, H = (int)((y1 - y0) / LAYER_CELL) + 2;
    if (W <= 0 || H <= 0 || (size_t)W * (size_t)H > ((size_t)4 << 20))
        return; /* too big: every layer drawn */
    size_t cells = (size_t)W * (size_t)H;
    if (cells > F->zbcap) {
        free(F->zb);
        F->zb = malloc(sizeof(float) * cells);
        F->zbcap = F->zb ? cells : 0;
        if (!F->zb)
            return;
    }
    for (size_t i = 0; i < cells; i++)
        F->zb[i] = -INFINITY;
    for (int mode = 0; mode < 2; mode++) {
        int m = 0;
        for (int i = 0; i < n; i++) {
            const hs_vertex *v = tri_of(F, F->keep[i]);
            float sx[3], sy[3], sz[3];
            for (int j = 0; j < 3; j++) {
                sx[j] = v[j].pos[0] * r[0] + v[j].pos[1] * r[1] + v[j].pos[2] * r[2];
                sy[j] = v[j].pos[0] * u[0] + v[j].pos[1] * u[1] + v[j].pos[2] * u[2];
                sz[j] = v[j].pos[0] * d[0] + v[j].pos[1] * d[1] + v[j].pos[2] * d[2];
            }
            int nearest = raster(F->zb, W, H, x0, y0, sx, sy, sz, mode);
            if (mode && nearest)
                F->keep[m++] = F->keep[i];
        }
        if (mode) {
            sw.dropped_tris = (uint32_t)(n - m);
            F->nkeep = m;
        }
    }
}

/* ---- render commands (ticket 66) ---- */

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

static void set_colour(void *cmd, float alpha)
{
    float *p = (float *)record(cmd, 0x39, 16);
    p[0] = p[1] = p[2] = 1.0f, p[3] = alpha;
}

static void set_rgba(void *cmd, const volatile float *rgb, float alpha)
{
    float *p = (float *)record(cmd, 0x39, 16);
    p[0] = rgb[0], p[1] = rgb[1], p[2] = rgb[2], p[3] = alpha;
}

/* Between begin and end: the flags `on` set and `off` cleared (0x80 blending,
 * 0x01 depth writes, 0x02 the depth test), drawn at alpha. */
static void blend_begin(void *cmd, uint32_t on, uint32_t off, float alpha)
{
    *(uint32_t *)record(cmd, 0x2b, 4) = on | off;
    if (on)
        set_flags(cmd, on, 1);
    if (off)
        set_flags(cmd, off, 0);
    set_colour(cmd, alpha);
}

static void blend_end(void *cmd)
{
    set_colour(cmd, 1.0f);
    record(cmd, 0x2c, 0);
}

/* ---- the map's draw ---- */

int fade_group(void *fade, void *cmd, const hs_vertex *mesh, int total, int first, int count, const hs_faces *faces,
               int turned, fade_draw_fn draw)
{
    fade_map *F = fade;
    if (!F || faces != F->faces)
        return 0;
    if (first == 0)
        frame(F, turned);
    int any = 0;
    for (int p = 0; p < F->npieces && !any; p++)
        any = F->k[p] > 0.0f;
    if (!any || first != 0 || count != total || total != 3 * F->ntg || !turned)
        return 0; /* every map is one group (camera-grill facts, section 1) */

    /* the opaque part: the game's triangles the view keeps and that don't fade, then the caps and side caps */
    hs_vertex *out = F->opaque;
    int n = 0;
    for (int t = 0; t < F->ntg; t++) {
        if ((faces->hidden && faces->hidden[t]) || (F->gpiece[t] >= 0 && F->k[F->gpiece[t]] > 0.0f))
            continue;
        memcpy(out + n, mesh + 3 * t, 3 * sizeof *out), n += 3;
    }
    for (int p = 0; p < F->npieces; p++)
        if (F->k[p] > 0.0f) {
            int a = F->cstart[p], b = F->cstart[p + 1];
            memcpy(out + n, F->caps + 3 * a, 3 * (size_t)(b - a) * sizeof *out), n += 3 * (b - a);
            if (sw.side_caps) {
                a = F->sstart[p], b = F->sstart[p + 1];
                memcpy(out + n, F->sides + 3 * a, 3 * (size_t)(b - a) * sizeof *out), n += 3 * (b - a);
            }
        }
    if (n > 0)
        draw(cmd, out, n);

    /* the new faces that don't fade: runs of the grouped copy, colours as lit this frame */
    for (int g = 0; g <= F->npieces;) {
        if (g > 0 && F->k[g - 1] > 0.0f) {
            g++;
            continue;
        }
        int a = F->nstart[g];
        while (g <= F->npieces && (g == 0 || F->k[g - 1] <= 0.0f))
            g++;
        int b = F->nstart[g];
        for (int i = a; i < b; i++)
            for (int j = 0; j < 3; j++)
                F->nf[3 * i + j].colour = faces->v[3 * F->norder[i] + j].colour;
        if (b > a)
            draw(cmd, F->nf + 3 * a, 3 * (b - a));
    }

    /* the faded Pieces, one layer, each at its own alpha */
    float d[3];
    if (!yaw_frame_to_eye(d))
        return 1;
    int changed = !F->keep_valid || fabsf(d[0] - F->keep_eye[0]) + fabsf(d[1] - F->keep_eye[1]) + fabsf(d[2] - F->keep_eye[2]) > 1e-5f;
    for (int p = 0; p < F->npieces && !changed; p++)
        changed = F->was[p] != (F->k[p] > 0.0f);
    if (changed) {
        layer_list(F, d);
        memcpy(F->keep_eye, d, sizeof d);
        for (int p = 0; p < F->npieces; p++)
            F->was[p] = F->k[p] > 0.0f;
        F->keep_valid = 1;
    }
    hs_vertex *fv = F->faded;
    sw.faded_tris = (uint32_t)F->nkeep;
    for (int i = 0; i < F->nkeep;) {
        int p = piece_of_ref(F, F->keep[i]), m = 0;
        for (; i < F->nkeep && piece_of_ref(F, F->keep[i]) == p; i++)
            memcpy(fv + m, F->keep[i] >= 0 ? &mesh[3 * F->keep[i]] : &faces->v[3 * (-1 - F->keep[i])], 3 * sizeof *fv),
                m += 3;
        float a = 1.0f - (1.0f - sw.alpha) * F->k[p];
        blend_begin(cmd, sw.piece_on, sw.piece_off, a);
        draw(cmd, fv, m);
        blend_end(cmd);
        fv += m; /* each Piece's draw keeps its own vertices */
    }
    return 1;
}

/* ---- Figures ---- */

/* A Figure's draw: the unit's own draw records, from the one after `from` to
 * `to`. The unit sets its own render state there: flags (0x2d: the depth test
 * 0x02 on, blending 0x80 on) and the depth compare (0x1f: 2, less), so the
 * flags set before it can't take the depth test away. Any flag it sets that
 * fig_off clears is left clear, and with fig_off's 0x02 the compare becomes 8
 * (always).
 * Returns the compare it set, to be put back after (-1: none). The records
 * are logged once (analysis). */
static int figure_commands(uint8_t *from, uint8_t *to)
{
    static int logged;
    char line[512];
    int len = 0, compare = -1;
    for (uint8_t *r = from; r != to && *(uint8_t **)r;) {
        r = *(uint8_t **)r;
        uint32_t id = *(uint32_t *)(r + 8) & 0xffff, size = *(uint32_t *)(r + 8) >> 16;
        uint32_t *p = (uint32_t *)(r + 0x10);
        if (!logged && len < (int)sizeof line - 40)
            len += snprintf(line + len, sizeof line - (size_t)len, " %x(%x,%x)", id, size >= 4 ? p[0] : 0,
                            size >= 8 ? p[1] : 0);
        if (id == 0x2d && size >= 8 && p[1])
            p[0] &= ~sw.fig_off;
        if (id == 0x1f && size >= 4 && (sw.fig_off & 0x02))
            compare = (int)p[0], p[0] = 8;
    }
    if (!logged) {
        logged = 1;
        line[len] = 0;
        log_line("fade: a Figure's draw records (analysis, id(payload)):%s", line);
    }
    return compare;
}

static void list_draw_hook(void *cmd, uint8_t *entry)
{
    list_draw(cmd, entry);
    if (!nfigures || GetTickCount64() - figures_at > 200)
        return;
    const uint8_t *obj = *(const uint8_t *const *)entry;
    for (int i = 0; i < nfigures; i++)
        if (figure_obj[i] == obj) {
            blend_begin(cmd, sw.fig_on, sw.fig_off, sw.figure_alpha);
            if (sw.fig_rgb[0] != 1.0f || sw.fig_rgb[1] != 1.0f || sw.fig_rgb[2] != 1.0f)
                set_rgba(cmd, sw.fig_rgb, sw.figure_alpha);
            uint8_t *tail = *(uint8_t **)((uint8_t *)cmd + 0x10);
            list_draw(cmd, entry);
            int compare = figure_commands(tail, *(uint8_t **)((uint8_t *)cmd + 0x10));
            blend_end(cmd);
            if (compare >= 0)
                *(uint32_t *)record(cmd, 0x1f, 4) = (uint32_t)compare;
            return;
        }
}

void fade_install(uint8_t *exe_base, code_range text)
{
    uint8_t *g, *ctor, *cb;
    int a = scan(text, BATTLE_PATTERN, &g), b = scan(text, UNIT_CTOR_PATTERN, &ctor), c = scan(text, LIST_DRAW_PATTERN, &cb);
    if (a != 1 || b != 1 || c != 1) {
        log_line("fade: battle getter, unit constructor and draw-list callback patterns: %d, %d and %d matches; "
                 "nothing fades",
                 a, b, c);
        return;
    }
    const char *why = NULL;
    void *gateway = hook_entry(cb, LIST_DRAW_STOLEN, (const void *)list_draw_hook, &why);
    if (!gateway) {
        log_line("fade: draw-list callback: %s; nothing fades", why);
        return;
    }
    list_draw = (list_draw_fn)gateway;
    battle_global = hook_rip_target(g, 3, 7);
    unit_vtable = hook_rip_target(ctor + UNIT_CTOR_LEA, 3, 7);
    log_line("fade: battle global at RVA %#llx (analysis copy: 0xd6ab80), unit vtable RVA %#llx (0x687e58), "
             "draw-list callback RVA %#llx (0x3a25f0) hooked; switch at %p",
             (unsigned long long)(battle_global - exe_base), (unsigned long long)(unit_vtable - exe_base),
             (unsigned long long)(cb - exe_base), (void *)&sw.on);
}
