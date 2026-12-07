#pragma once

#include <stdint.h>

#include "hidden_sides.h"
#include "scan.h"

/* Finds the map mesh's group draw by pattern and hooks it so the game draws
 * the Hidden Sides too (hidden_sides_hook.c). Call once, after decryption. */
void hidden_sides_install(uint8_t *exe_base, code_range text);

/* Ticket 21: whether the map drawn this frame (its own faces and its Hidden
 * Sides) hides point p from a viewer far along the unit direction d: a face
 * turned toward d crosses the ray from p. Returns -1 if no map is loaded. */
int hidden_sides_ray_blocked(const float p[3], const float d[3]);

/* Ticket 37: where the line through p along the unit direction d meets the
 * map's own mesh, on a face a viewer looking along d sees: the signed distance
 * from p of the hit nearest p, either side. Returns 0 if there is none or no
 * map is loaded. */
int hidden_sides_ray_nearest(const float p[3], const float d[3], float *t);

/* Ticket 47: the map mesh drawn this frame (a triangle list of *count
 * vertices) and its key in *sum, or NULL if no map is loaded. */
const hs_vertex *hidden_sides_map_mesh(int *count, uint32_t *sum);

/* Ticket 68: the new faces a turned view draws with that mesh this frame (a
 * triangle list of *count vertices), or NULL if there are none yet. */
const hs_vertex *hidden_sides_turned_faces(int *count);
