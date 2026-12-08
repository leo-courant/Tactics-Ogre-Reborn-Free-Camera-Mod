#pragma once

#include <stdint.h>

#include "hidden_sides.h"
#include "scan.h"

/* Walls and houses fade out of the way (ticket 67, ADR 0008): fade.c. */

/* Finds the battle (its units, for the Figures), the unit vtable and the
 * draw list's callback, which draws each Figure. Call once, after decryption. */
void fade_install(uint8_t *exe_base, code_range text);

/* Works out a map's Pieces from its shape (once per mesh, on the build worker):
 * the game's mesh (count vertices) and its built Hidden Sides. Returns NULL if
 * the map has none or memory runs out; free it with fade_free. */
void *fade_prepare(const hs_vertex *mesh, int count, const hs_faces *faces);
void fade_free(void *fade);

/* Draws vertices as a triangle list, kept inside the vertex ring and unmerged
 * with the draw before (hidden_sides_hook.c). */
typedef void (*fade_draw_fn)(void *cmd, const hs_vertex *v, int n);

/* At the map's group draw: once a frame, works out what fades (again only when
 * the view has changed) and which units show as Figures (again when the view or
 * a unit has changed), then, if any Piece fades, draws the group itself (the game's
 * triangles the view keeps, the new faces nv[0..nn), the caps and the faded
 * Pieces) and returns 1. Returns 0 when the caller should draw as usual. */
int fade_group(void *fade, void *cmd, const hs_vertex *mesh, int total, int first, int count, const hs_faces *faces,
               int turned, fade_draw_fn draw);
