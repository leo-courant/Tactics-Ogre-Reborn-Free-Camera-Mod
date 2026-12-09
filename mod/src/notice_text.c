/* The Version Notice's font and layout (ticket 83). See notice_text.h. */

#include <string.h>

#include "notice_text.h"

/* The font, drawn for the mod: '#' lit, '.' not. Each block names its
 * characters, then gives the nine rows of their glyphs, five pixels each, one
 * space between glyphs. Capitals and digits stand on row 6; g j p q y , ;
 * hang down to row 8. */
static const struct {
    const char *chars;
    const char *rows[NOTICE_GLYPH_H];
} SHEET[] = {
    {"ABCDEFGHIJKLM",
     {".###. ####. .###. ####. ##### ##### .###. #...# .###. ..### #...# #.... #...#",
      "#...# #...# #...# #...# #.... #.... #...# #...# ..#.. ...#. #..#. #.... ##.##",
      "#...# #...# #.... #...# #.... #.... #.... #...# ..#.. ...#. #.#.. #.... #.#.#",
      "##### ####. #.... #...# ####. ####. #.### ##### ..#.. ...#. ##... #.... #.#.#",
      "#...# #...# #.... #...# #.... #.... #...# #...# ..#.. ...#. #.#.. #.... #...#",
      "#...# #...# #...# #...# #.... #.... #...# #...# ..#.. #..#. #..#. #.... #...#",
      "#...# ####. .###. ####. ##### #.... .#### #...# .###. .##.. #...# ##### #...#",
      "..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... .....",
      "..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ....."}},
    {"NOPQRSTUVWXYZ",
     {"#...# .###. ####. .###. ####. .#### ##### #...# #...# #...# #...# #...# #####",
      "#...# #...# #...# #...# #...# #.... ..#.. #...# #...# #...# #...# #...# ....#",
      "##..# #...# #...# #...# #...# #.... ..#.. #...# #...# #...# .#.#. .#.#. ...#.",
      "#.#.# #...# ####. #...# ####. .###. ..#.. #...# #...# #.#.# ..#.. ..#.. ..#..",
      "#..## #...# #.... #.#.# #.#.. ....# ..#.. #...# #...# #.#.# .#.#. ..#.. .#...",
      "#...# #...# #.... #..#. #..#. ....# ..#.. #...# .#.#. #.#.# #...# ..#.. #....",
      "#...# .###. #.... .##.# #...# ####. ..#.. .###. ..#.. .#.#. #...# ..#.. #####",
      "..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... .....",
      "..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ....."}},
    {"abcdefghijklm",
     {"..... #.... ..... ....# ..... ..##. ..... #.... ..#.. ...#. #.... .##.. .....",
      "..... #.... ..... ....# ..... .#..# ..... #.... ..... ..... #.... ..#.. .....",
      ".###. ####. .###. .#### .###. .#... .#### #.##. .##.. ..##. #..#. ..#.. ##.#.",
      "....# #...# #.... #...# #...# ###.. #...# ##..# ..#.. ...#. #.#.. ..#.. #.#.#",
      ".#### #...# #.... #...# ##### .#... #...# #...# ..#.. ...#. ##... ..#.. #.#.#",
      "#...# #...# #...# #...# #.... .#... #...# #...# ..#.. ...#. #.#.. ..#.. #.#.#",
      ".#### ####. .###. .#### .###. .#... .#### #...# .###. ...#. #..#. .###. #.#.#",
      "..... ..... ..... ..... ..... ..... ....# ..... ..... #..#. ..... ..... .....",
      "..... ..... ..... ..... ..... ..... .###. ..... ..... .##.. ..... ..... ....."}},
    {"nopqrstuvwxyz",
     {"..... ..... ..... ..... ..... ..... .#... ..... ..... ..... ..... ..... .....",
      "..... ..... ..... ..... ..... ..... .#... ..... ..... ..... ..... ..... .....",
      "#.##. .###. ####. .#### #.##. .#### ###.. #...# #...# #...# #...# #...# #####",
      "##..# #...# #...# #...# ##..# #.... .#... #...# #...# #...# .#.#. #...# ...#.",
      "#...# #...# #...# #...# #.... .###. .#... #...# #...# #.#.# ..#.. #...# ..#..",
      "#...# #...# #...# #...# #.... ....# .#..# #..## .#.#. #.#.# .#.#. #...# .#...",
      "#...# .###. ####. .#### #.... ####. ..##. .##.# ..#.. .#.#. #...# .#### #####",
      "..... ..... #.... ....# ..... ..... ..... ..... ..... ..... ..... ....# .....",
      "..... ..... #.... ....# ..... ..... ..... ..... ..... ..... ..... .###. ....."}},
    {"0123456789",
     {".###. ..#.. .###. ##### ...#. ##### ..##. ##### .###. .###.",
      "#...# .##.. #...# ...#. ..##. #.... .#... ....# #...# #...#",
      "#..## ..#.. ....# ..#.. .#.#. ####. #.... ...#. #...# #...#",
      "#.#.# ..#.. ...#. ...#. #..#. ....# ####. ..#.. .###. .####",
      "##..# ..#.. ..#.. ....# ##### ....# #...# .#... #...# ....#",
      "#...# ..#.. .#... #...# ...#. #...# #...# .#... #...# ...#.",
      ".###. .###. ##### .###. ...#. .###. .###. .#... .###. .##..",
      "..... ..... ..... ..... ..... ..... ..... ..... ..... .....",
      "..... ..... ..... ..... ..... ..... ..... ..... ..... ....."}},
    {" .,:;-_()/'!?+=",
     {"..... ..... ..... ..... ..... ..... ..... ...#. .#... ....# ..#.. ..#.. .###. ..... .....",
      "..... ..... ..... ..... ..... ..... ..... ..#.. ..#.. ....# ..#.. ..#.. #...# ..... .....",
      "..... ..... ..... .##.. .##.. ..... ..... .#... ...#. ...#. .#... ..#.. ....# ..#.. .....",
      "..... ..... ..... .##.. .##.. ..... ..... .#... ...#. ..#.. ..... ..#.. ...#. ..#.. #####",
      "..... ..... ..... ..... ..... ##### ..... .#... ...#. .#... ..... ..#.. ..#.. ##### .....",
      "..... .##.. .##.. .##.. .##.. ..... ..... ..#.. ..#.. #.... ..... ..... ..... ..#.. #####",
      "..... .##.. .##.. .##.. .##.. ..... ..... ...#. .#... #.... ..... ..#.. ..#.. ..#.. .....",
      "..... ..... ..#.. ..... ..#.. ..... ##### ..... ..... ..... ..... ..... ..... ..... .....",
      "..... ..... .#... ..... .#... ..... ..... ..... ..... ..... ..... ..... ..... ..... ....."}},
};

/* glyph[c][row]: bit 4 the leftmost pixel. */
static unsigned char glyph[128][NOTICE_GLYPH_H];
static unsigned char known[128];

static void load_font(void)
{
    static int loaded;
    if (loaded)
        return;
    for (size_t b = 0; b < sizeof SHEET / sizeof SHEET[0]; b++)
        for (int i = 0; SHEET[b].chars[i]; i++) {
            unsigned char c = (unsigned char)SHEET[b].chars[i];
            for (int r = 0; r < NOTICE_GLYPH_H; r++) {
                const char *p = SHEET[b].rows[r] + i * (NOTICE_GLYPH_W + 1);
                unsigned char bits = 0;
                for (int k = 0; k < NOTICE_GLYPH_W; k++)
                    bits = (unsigned char)(bits << 1 | (p[k] == '#'));
                glyph[c][r] = bits;
            }
            known[c] = 1;
        }
    loaded = 1;
}

int notice_scale(int screen_h)
{
    /* 3 at 800 (the Steam Deck) and 1080, 5 at 1440, 7 at 2160. */
    int s = (screen_h + 160) / 320;
    return s < 2 ? 2 : s;
}

/* One glyph's runs of lit pixels, runs of the same span in rows one under the
 * other merged into one rectangle. Returns how many it wrote. */
static int glyph_rects(unsigned char c, int x, int y, int s, notice_rect *out, int room)
{
    if (c >= 128 || !known[c])
        c = '?';
    int n = 0, open_from = 0; /* rects from open_from end on the row above */
    for (int r = 0; r < NOTICE_GLYPH_H; r++) {
        int row_start = n;
        unsigned bits = glyph[c][r];
        for (int k = 0; k < NOTICE_GLYPH_W;) {
            if (!(bits & (0x10u >> k))) {
                k++;
                continue;
            }
            int e = k;
            while (e < NOTICE_GLYPH_W && (bits & (0x10u >> e)))
                e++;
            int rx = x + k * s, rw = (e - k) * s, j;
            for (j = open_from; j < row_start; j++)
                if (out[j].x == rx && out[j].w == rw && out[j].y + out[j].h == y + r * s)
                    break;
            if (j < row_start) { /* extend it down, and keep it open for the next row */
                notice_rect t = out[j];
                t.h += s;
                memmove(out + j, out + j + 1, sizeof *out * (size_t)(n - j - 1));
                out[n - 1] = t;
                row_start--;
            } else if (n < room) {
                out[n++] = (notice_rect){rx, y + r * s, rw, s, 0};
            }
            k = e;
        }
        open_from = row_start;
    }
    return n;
}

int notice_layout(const char *text, int x, int y, int scale, int max_w, notice_rect *out, int max, int *w, int *h)
{
    load_font();
    int s = scale, per_line = max_w / (NOTICE_ADVANCE * s);
    if (per_line < 1)
        per_line = 1;
    int n = 0, lines = 0, widest = 0, half = max / 2;
    const char *p = text;
    while (*p) {
        /* One line: as many whole words as fit (a longer word is cut). */
        const char *end = p, *fit = NULL;
        while (*end && *end != '\n' && end - p <= per_line) {
            if (*end == ' ')
                fit = end;
            end++;
        }
        if (end - p > per_line)
            end = fit && fit > p ? fit : p + per_line;
        int len = (int)(end - p);
        for (int i = 0; i < len; i++)
            n += glyph_rects((unsigned char)p[i], x + i * NOTICE_ADVANCE * s, y + lines * NOTICE_LINE * s, s,
                             out + n, half - n);
        if (len > widest)
            widest = len;
        lines++;
        p = end;
        if (*p == '\n' || *p == ' ')
            p++;
    }
    /* Shadows first: move the text up the array and put its shadow before it. */
    memmove(out + n, out, sizeof *out * (size_t)n);
    for (int i = 0; i < n; i++) {
        out[i] = out[n + i];
        out[i].x += s, out[i].y += s, out[i].shadow = 1;
    }
    if (w)
        *w = widest * NOTICE_ADVANCE * s;
    if (h)
        *h = lines ? ((lines - 1) * NOTICE_LINE + NOTICE_GLYPH_H + 1) * s : 0;
    return 2 * n;
}
