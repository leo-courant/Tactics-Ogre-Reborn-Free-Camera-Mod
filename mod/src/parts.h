#pragma once

/* The mod's parts, and which of them a turned view needs (ADR 0009, ticket
 * 84). Each part finds its piece of the game's code by pattern (docs/mod.md,
 * "How the mod finds the game's code"), so a game update can leave some of
 * them unable to start. If any needed part is off, Camera Mode stays off for
 * the session and the view is never turned: the game plays as stock. The
 * extras only add to a turned view, so each can be off on its own.
 *
 * The table in parts.c is the one place that says which is which; the
 * Version Notice's count (ticket 83) reads it through parts_off(). Each
 * part's install function returns 1 if it started, 0 if it is off, and logs
 * why; dllmain.c hands that to part_started. */

typedef enum {
    /* Needed: a turned view without one of these looks broken. */
    PART_YAW,          /* yaw.c: View build, frame camera */
    PART_HIDDEN_SIDES, /* hidden_sides_hook.c: group draw */
    PART_FACING,       /* facing.c: sprite bank */
    PART_PLACEMENT,    /* placement.c: unit sprite offset */
    PART_CURSOR,       /* cursor.c: cursor move, facing choice (Camera-relative Input) */
    PART_KEEP_VIEW,    /* keep_view.c: the pan, the cursor following, the view step's clamp, keeping a point on screen */
    PART_KBM,          /* kbm.c: PeekMessageW, GetCursorPos imports */
    PART_CAMERA_MODE,  /* dllmain.c's pad poll, camera_mode.c: camera input, pad read */
    /* Extras: each only adds to a turned view. */
    PART_FIGURES,      /* fade.c: battle getter, unit constructor, draw-list callback */
    PART_CURSOR_HAND,  /* facing.c: the cursor hand's sprite */
    PART_MAP_OBJECTS,  /* map_objects.c: draw-list queue, constructor, set-direction */
    PART_GROUND,       /* ground.c: battle getter (a player's turn about the cursor) */
    PART_GLOW,         /* glow.c: effect quad call, world matrix */
    PART_COUNT
} part;

/* Records whether a part started (ok 1) or not (0). Call once per part. */
void part_started(part p, int ok);

/* Whether every needed part has started: a turned view is allowed. */
int parts_turning(void);

/* How many parts were tried and didn't start, needed and extras. */
int parts_off(void);

/* After the needed parts: logs, if one is off, that Camera Mode is off for
 * the session and why. Then the extras are left out (dllmain.c). */
void parts_log_turning(void);

/* After all: one line, all started or which are off. */
void parts_log_summary(void);
