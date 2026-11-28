#pragma once

/* Hidden Sides: the faces a battle map lacks, built from the map mesh the game
 * has loaded (ADR 0003, docs/battle-maps.md, docs/hidden-sides-build.md).
 *
 * Platform-neutral: no Windows calls, so tools/hstest can run the same code
 * natively against map files. */

#include <stdint.h>

/* One vertex of the game's map mesh: 36 bytes, as in the vertex block. */
typedef struct {
    float pos[3];
    float nrm[3];
    uint32_t colour; /* BGRA; the game animates it (BgColorMimeAnime) */
    float uv[2];
} hs_vertex;

_Static_assert(sizeof(hs_vertex) == 36, "hs_vertex must match the game's 36-byte vertex");

/* Where a new vertex takes its colour from, as blends of mesh vertices, so the
 * game's lighting animation carries over. */
typedef struct {
    uint32_t src[3]; /* far light: the source triangle the texture comes from */
    float w[3];
    uint32_t lit[6];  /* near light: the tops at the face's upper edge and foot */
    float lw[6];
    float scale;      /* near light: RGB factor, sides against tops; 0 = none, use far */
} hs_colour_src;

typedef struct {
    int planes;      /* candidate planes looked at */
    int pieces;      /* face pieces built (one cell-step each, or part of one) */
    int covered;     /* pieces skipped because the map already has that face */
    int no_source;   /* pieces with no face behind them to borrow a texture from */
    int fallback;    /* ... of which were built anyway (the solid is there: a piece
                        below them had a source), with the nearest riser's texture;
                        the rest were dropped */
    /* Ticket 16: a riser tile is painted for its edges (the top above it, what
       it stands on). */
    int misfit;      /* pieces whose far-side tile was painted for other edges */
    int resourced;   /* ... given the nearest tile that suits their own edges better */
    int earth;       /* pieces below the solid's own walls, given plain earth (the map's edge) */
    int feature;     /* ticket 14: castle-back pieces whose front tile is a one-off (gate, torch,
                        banner), given the front's plain masonry (counted in resourced if found) */
} hs_stats;

typedef struct {
    hs_vertex *v;         /* new triangles, 3 vertices each, sorted by src_first */
    hs_colour_src *cs;    /* per new vertex */
    uint32_t *src_first;  /* per new triangle: first vertex of the source triangle */
    int count;            /* new vertices */
    hs_stats stats;
} hs_faces;

/* hs_build flags. */
#define HS_MATCH_EDGES 1 /* ticket 16: a piece whose far-side tile is painted for other edges (a
                            water line, a grass overhang) takes a tile that suits its own */
#define HS_PLAIN_CASTLE 2 /* ticket 14: a castle back takes only its front's generic tiles (texture
                             patches the atlas reuses), never its gate, banner or torch glow */

/* Builds the missing -x and -z faces of a mesh (a non-indexed triangle list of
 * count vertices). Returns 0 on success, -1 if out of memory. On success *out
 * owns its arrays; release them with hs_free. */
int hs_build(const hs_vertex *mesh, int count, int flags, hs_faces *out);

/* Copies the source colours into the new vertices (once a frame): lit where they
 * stand if lit_here (ticket 16), else as their far side is. */
void hs_update_colours(const hs_vertex *mesh, hs_faces *f, int lit_here);

/* The new vertices whose texture comes from mesh vertices [first, first+count):
 * the ones to draw with that group of the mesh. */
void hs_group_range(const hs_faces *f, int first, int count, int *start, int *n);

void hs_free(hs_faces *f);
