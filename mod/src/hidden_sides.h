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

/* Where a new vertex takes its colour from: a blend of one source triangle's
 * three vertices, so the game's lighting animation carries over. */
typedef struct {
    uint32_t src[3];
    float w[3];
} hs_colour_src;

typedef struct {
    int planes;      /* candidate planes looked at */
    int pieces;      /* face pieces built (one cell-step each, or part of one) */
    int covered;     /* pieces skipped because the map already has that face */
    int no_source;   /* pieces with no face behind them to borrow a texture from */
    int fallback;    /* ... of which were built anyway (the solid is there: a piece
                        below them had a source), with the nearest riser's texture;
                        the rest were dropped */
} hs_stats;

typedef struct {
    hs_vertex *v;         /* new triangles, 3 vertices each, sorted by src_first */
    hs_colour_src *cs;    /* per new vertex */
    uint32_t *src_first;  /* per new triangle: first vertex of the source triangle */
    int count;            /* new vertices */
    hs_stats stats;
} hs_faces;

/* Builds the missing -x and -z faces of a mesh (a non-indexed triangle list of
 * count vertices). Returns 0 on success, -1 if out of memory. On success *out
 * owns its arrays; release them with hs_free. */
int hs_build(const hs_vertex *mesh, int count, hs_faces *out);

/* Copies the source colours into the new vertices (once a frame). */
void hs_update_colours(const hs_vertex *mesh, hs_faces *f);

/* The new vertices whose texture comes from mesh vertices [first, first+count):
 * the ones to draw with that group of the mesh. */
void hs_group_range(const hs_faces *f, int first, int count, int *start, int *n);

void hs_free(hs_faces *f);
