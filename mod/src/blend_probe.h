#pragma once

#include "hidden_sides.h"

/* Ticket 66's probe: can part of the map be drawn see-through with the game's
 * own render commands? Analysis only, off unless tools/memscan/blend_probe.py
 * switches it on in the running game (blend_probe.c). */

/* Whether the probe is on; if so it works out this frame's window. */
int blend_probe_on(void);

/* Whether a triangle of the map (3 vertices) lies in the window. */
int blend_probe_selects(const hs_vertex *tri);

/* What to do with the window's faces: 0 draw them see-through after the rest
 * (between begin and end), 1 leave them out (a hole), 2 draw them after the
 * rest unchanged (a control). */
int blend_probe_pass(void);

/* Records the probe's state commands around the window's faces; n is how many
 * vertices are drawn between, for the log. */
void blend_probe_begin(void *cmd, int n);
void blend_probe_end(void *cmd);
