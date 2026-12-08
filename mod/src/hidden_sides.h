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
    int seethrough;  /* ticket 46: pieces whose tile would have shown the sky through its cut-out texels
                        where the game shows none, given a tile with none (needs the cut-out mask) */
    int opened;      /* ticket 46, round 2: wall samples whose foot went down to the top a turned view sees under
                        an invisible top or an overhang (open_foot; needs the cut-out mask) */
} hs_stats;

/* Ticket 19: one tile of new face painted by hand in the editor (tools/editor),
 * and what it shows instead of the generator's choice. A tile is one cell by one
 * height step of a new face. It is named by where it sits, never by the
 * generator's piece numbers, so later changes to the generator keep the edits.
 * The source is always the game's own texture, named by coordinates: a tile of
 * the map, or a rectangle of its atlas. */
#define HS_SRC_SIDE 1 /* a side tile of the map: facing src_sign * src_axis, at src_plane, cell src_s, step src_k */
#define HS_SRC_TOP 2  /* the top over the cell x = src_s, z = src_k */
#define HS_SRC_RECT 3 /* the atlas rectangle rect = u0, v0, u1, v1 (v0 the top row) */
/* Ticket 48: not a tile but a cut of a floating map's base, made in the editor:
 * the block under the cell x = s, z = k (whole world units, the cell's corner)
 * ends at height step src_k instead of further down (axis is 1). The base is
 * raised, never lowered, and never thinner than the least thickness the
 * generator keeps (one cell); whatever the cut opens gets its faces. */
#define HS_BASE 4
/* Ticket 60: on the twelve sky maps that hang as a floating staircase (ADR 0006), the user's foot of a
 * column, made in the editor's Base tool: the block under the cell x = s, z = k ends at height step src_k,
 * above the generator's underside (a cut, never thinner than HS_BASE's least thickness) or below it (a
 * deepened column, never below the mesh's lowest point). A cut goes through the game's own sides on turned
 * views, and the new last row takes the crumbling tile, as ticket 59's depth clamp does. Elsewhere it is
 * counted as missed. For one cell the later of its base and foot lines wins. */
#define HS_FOOT 5
typedef struct {
    int axis;     /* 0 = x, 2 = z: the new face points -axis (+axis with front); 1 for HS_BASE and HS_FOOT */
    int front;    /* ticket 48: a front face of a floating map's base, pointing +axis */
    float plane;  /* its a-value */
    int s, k;     /* the tile: cell along the other axis, height step */
    int kind;     /* HS_SRC_* */
    int src_axis; /* side: 0 or 2 */
    int src_sign; /* side: +1 or -1 */
    float src_plane;
    int src_s, src_k;
    float rect[4];
    int mirror; /* tile to source: u (along s, 0..1 across the tile) becomes 1 - u first, */
    int turns;  /* then (u, v) becomes (v, 1 - u) this many times; v counts up the tile */
} hs_edit;

/* Ticket 34: a floating map's base. On a map that floats (an island over the
 * sky), every block of an island is closed down to one flat base, with front
 * faces (+x, +z) and lids that only a turned view draws, and some of the game's
 * own triangles (its rock points under the old fringe, see-through tiles the
 * base now stands behind) are left out of a turned view. The Default View (yaw
 * 0) draws the game's mesh whole and only the new faces it always drew, so it
 * stays the game's picture. Ground maps get none of this. */
typedef struct {
    hs_vertex *v;         /* new triangles, 3 vertices each, sorted by src_first: what a turned view draws */
    hs_colour_src *cs;    /* per new vertex */
    uint32_t *src_first;  /* per new triangle: first vertex of the source triangle */
    hs_edit *shows;       /* per new triangle, with HS_RECORD_TILES only: its tile and what it shows */
    int count;            /* new vertices */
    /* Ticket 34: the Default View's subset of v (no front faces, no lids), in v's order. On a map
       that doesn't float it is all of v, and v0 == v (no copy). */
    hs_vertex *v0;
    uint32_t *src_first0; /* per triangle of v0 */
    int *of0;             /* per triangle of v0: its triangle in v (NULL when v0 == v) */
    int count0;           /* vertices of v0 */
    unsigned char *turned; /* per new triangle: 1 if only a turned view draws it (NULL if none is) */
    unsigned char *hidden; /* per triangle of the mesh: 1 if a turned view leaves it out (NULL if none is) */
    int hidden_count;     /* triangles of the mesh a turned view leaves out */
    int floating;         /* ticket 34: the map floats (its base is built) */
    int cutout_used;      /* ticket 34: the atlas's cut-out mask was given and used */
    hs_stats stats;
    int edited, missed;   /* ticket 19: edits applied, and edits whose tile has no new face */
    int cuts;             /* ticket 48: of the edits applied, cuts of the base (HS_BASE, and ticket 60's HS_FOOT) */
    /* Ticket 48, with HS_RECORD_TILES on a floating map: each cell of the base, for the editor. */
    struct hs_base_cell *base;
    int base_cells;
} hs_faces;

/* Ticket 48: one cell of a floating map's base, as the editor shows it. Heights in steps. */
typedef struct hs_base_cell {
    int x, z;     /* the cell's corner, whole world units (as a base line names it) */
    float top;    /* its top */
    float bot;    /* where the generator ends its block (round 8: the island's flat base) */
    float low;    /* the highest a cut can raise it to: the least thickness under its lowest top */
    float own;    /* the lowest foot of the game's own sides that hang on nothing round it, or NaN */
    float cut;    /* where it ends with the cuts applied (bot if none) */
    float deep;   /* ticket 60: the lowest a foot line can bring it to (the mesh's lowest point), NaN where
                     foot lines don't apply (maps other than the twelve sky maps) */
} hs_base_cell;

/* Ticket 34: which texels of the map's colour atlas the game cuts out (alpha 0;
 * the atlases hold only 0 or 251..255). One bit a texel, row by row from the
 * atlas's first row (uv v = 0), bit x % 8 of byte (y * HS_ATLAS_W + x) / 8.
 * Made at install time from the map file (tools/editor/meshes.py), since the
 * mod has no access to the decoded atlas. A floating map's base needs it to
 * tell see-through tiles from solid ones. */
#define HS_ATLAS_W 2048
#define HS_ATLAS_H 1024
#define HS_CUTOUT_BYTES (HS_ATLAS_W * HS_ATLAS_H / 8)

/* hs_build flags. */
#define HS_MATCH_EDGES 1 /* ticket 16: a piece whose far-side tile is painted for other edges (a
                            water line, a grass overhang) takes a tile that suits its own */
#define HS_PLAIN_CASTLE 2 /* ticket 14: a castle back takes only its front's generic tiles (texture
                             patches the atlas reuses), never its gate, banner or torch glow */
#define HS_RECORD_TILES 4 /* ticket 19: fill hs_faces.shows, for the editor's eyedropper */

/* Builds the missing -x and -z faces of a mesh (a non-indexed triangle list of
 * count vertices). Returns 0 on success, -1 if out of memory. On success *out
 * owns its arrays; release them with hs_free. */
int hs_build(const hs_vertex *mesh, int count, int flags, hs_faces *out);

/* The same, then the user's edits on top (ticket 19). */
int hs_build_edited(const hs_vertex *mesh, int count, int flags, const hs_edit *edits, int nedits, hs_faces *out);

/* The same, with the atlas's cut-out mask (HS_CUTOUT_BYTES, or NULL if there is
 * none: a floating map then gets a rougher base, see out->cutout_used, and a
 * wall elsewhere may take a see-through tile, ticket 46, see stats.seethrough). */
int hs_build_full(const hs_vertex *mesh, int count, int flags, const hs_edit *edits, int nedits,
                  const uint8_t *cutout, hs_faces *out);


/* A mesh's key: an FNV-1a hash of 64 sampled positions. The hook tells loaded
 * meshes apart by it and its vertex count, and an edits file names its mesh so.
 * Variants of a map with the same geometry get the same key and so share edits;
 * tools/editor/meshes.py checks that no two different meshes share one. The
 * same map under several meshes (ticket 24) shares one file that names each. */
uint32_t hs_mesh_sum(const hs_vertex *v, int count);

/* Reads an edits file (the format is in tools/editor/README.md): fills *edits
 * (malloc'd; free it), how many mesh lines it has (*meshes), and whether one of
 * them names this mesh, count vertices with key sum (*matched). *story_room (if
 * not NULL) is set when the file has the `story room` mark (ticket 40): its
 * meshes are drawn as the game draws them, with no Hidden Sides. Returns the
 * number of edits, or -1 for a malformed line (*bad_line gets its number) or
 * out of memory. */
int hs_parse_edits(const char *text, int count, uint32_t sum, hs_edit **edits, int *meshes, int *matched,
                   int *story_room, int *bad_line);

/* One edit as a line of that format, without the newline. Returns its length. */
int hs_format_edit(const hs_edit *e, char *buf, int size);

/* Copies the source colours into the new vertices (once a frame): lit where they
 * stand if lit_here (ticket 16), else as their far side is. hs_update_colours
 * refreshes v and v0; hs_update_view_colours only the view the frame draws
 * (ticket 34): turned, v; else v0, which on a floating map is apart from v and
 * several times smaller. */
void hs_update_colours(const hs_vertex *mesh, hs_faces *f, int lit_here);
void hs_update_view_colours(const hs_vertex *mesh, hs_faces *f, int lit_here, int turned);

/* The new vertices whose texture comes from mesh vertices [first, first+count):
 * the ones to draw with that group of the mesh, in v. */
void hs_group_range(const hs_faces *f, int first, int count, int *start, int *n);

/* The same for one view (ticket 34): turned, in v; else in v0. *verts gets the
 * first of them. */
void hs_view_range(const hs_faces *f, int turned, int first, int count, const hs_vertex **verts, int *n);

void hs_free(hs_faces *f);
