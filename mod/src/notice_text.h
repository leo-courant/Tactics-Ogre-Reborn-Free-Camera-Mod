#pragma once

/* The Version Notice's text as rectangles (ticket 83): a 5 x 9 pixel font of
 * the mod's own, built into the DLL, nothing from the game. notice.c draws
 * the rectangles; this file only lays them out, so it builds and is checked
 * off the game too (analysis/ticket83). */

typedef struct {
    int x, y, w, h; /* screen pixels, y down */
    int shadow;     /* 1: the drop shadow, drawn first */
} notice_rect;

/* The font: each glyph is 5 pixels wide and 9 high (capitals use rows 0-6,
 * descenders rows 7-8), each character advances 6. Lines are 11 apart. */
#define NOTICE_GLYPH_W 5
#define NOTICE_GLYPH_H 9
#define NOTICE_ADVANCE 6
#define NOTICE_LINE 11

/* The font pixel's size in screen pixels for a screen this many pixels high. */
int notice_scale(int screen_h);

/* Lays text out from (x, y), each font pixel scale x scale screen pixels,
 * wrapping at spaces to stay within max_w pixels; '\n' breaks a line. Each
 * run of lit pixels is one rectangle, its shadow one font pixel down and
 * right; shadows come first in out. Returns the number of rectangles (at
 * most max); *w and *h get the text's size, shadow included. */
int notice_layout(const char *text, int x, int y, int scale, int max_w, notice_rect *out, int max, int *w, int *h);
