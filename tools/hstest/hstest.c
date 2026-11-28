/* hstest: run the mod's Hidden Sides generator (mod/src/hidden_sides.c) natively
 * on a map's vertex block, as dumped by `tools/mapfile/bgmap.py dump`.
 *
 *   hstest VERTS.bin                 one line of stats
 *   hstest VERTS.bin NEW.bin [MODE [EDITS.txt|- [SHOWS.txt]]]
 *                                    also write the new vertices (same 36-byte layout)
 *
 * MODE: on (default) as the mod draws them; t16 with ticket 16's structure backs
 * (a castle back mirrors its whole front); t13 with ticket 13's textures and
 * light; farlight with today's textures but the far side's light.
 *
 * EDITS (ticket 19): the user's edits, applied on top (tools/editor/README.md).
 * SHOWS: write, per new triangle, one line in the edits format naming its tile
 * and what it shows; the editor's eyedropper reads it.
 *
 * The stats line ends with the mesh's key (count and hs_mesh_sum) and, with
 * EDITS, how many edits applied and how many found no new face.
 *
 * Build and run with tools/hstest/run.sh. Analysis tool only. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../../mod/src/hidden_sides.h"

static char *slurp(const char *path, long *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)*size + 37);
    if (!b || fread(b, 1, (size_t)*size, f) != (size_t)*size) {
        fprintf(stderr, "read failed: %s\n", path);
        exit(1);
    }
    b[*size] = 0;
    fclose(f);
    return b;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: hstest VERTS.bin [NEW.bin [MODE [EDITS.txt|- [SHOWS.txt]]]]\n");
        return 2;
    }
    long size;
    hs_vertex *v = (hs_vertex *)slurp(argv[1], &size);
    int count = (int)(size / 36);

    const char *mode = argc > 3 ? argv[3] : "on";
    int flags = !strcmp(mode, "t13") ? 0 : !strcmp(mode, "t16") ? HS_MATCH_EDGES : HS_MATCH_EDGES | HS_PLAIN_CASTLE;
    int lit_here = strcmp(mode, "t13") && strcmp(mode, "farlight");

    hs_edit *edits = NULL;
    int nedits = 0;
    if (argc > 4 && strcmp(argv[4], "-")) {
        long esize;
        char *text = slurp(argv[4], &esize);
        int mcount, bad;
        uint32_t msum;
        nedits = hs_parse_edits(text, &edits, &mcount, &msum, &bad);
        if (nedits < 0) {
            fprintf(stderr, "%s:%d: not an edit\n", argv[4], bad);
            return 1;
        }
        if (mcount && (mcount != count || msum != hs_mesh_sum(v, count)))
            fprintf(stderr, "%s: edits for another mesh (%d %08x)\n", argv[4], mcount, msum);
        free(text);
    }
    const char *shows_path = argc > 5 ? argv[5] : NULL;
    if (shows_path)
        flags |= HS_RECORD_TILES;

    clock_t t0 = clock();
    hs_faces out;
    int rc = hs_build_edited(v, count, flags, edits, nedits, &out);
    double ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;
    if (rc < 0) {
        fprintf(stderr, "hs_build failed\n");
        return 1;
    }
    hs_update_colours(v, &out, lit_here);
    int gs, gn;
    hs_group_range(&out, 0, count, &gs, &gn);
    printf("%s vertices %d new %d (in group range %d) planes %d pieces %d covered %d no_source %d "
           "fallback %d  misfit %d feature %d resourced %d earth %d  %.1f ms  mesh %d %08x",
           argv[1], count, out.count, gn, out.stats.planes, out.stats.pieces, out.stats.covered,
           out.stats.no_source, out.stats.fallback, out.stats.misfit, out.stats.feature, out.stats.resourced,
           out.stats.earth, ms, count, hs_mesh_sum(v, count));
    if (argc > 4 && strcmp(argv[4], "-"))
        printf("  edits %d applied %d missed %d", nedits, out.edited, out.missed);
    printf("\n");
    if (argc > 2) {
        FILE *o = fopen(argv[2], "wb");
        if (!o || fwrite(out.v, 36, (size_t)out.count, o) != (size_t)out.count) {
            perror(argv[2]);
            return 1;
        }
        fclose(o);
    }
    if (shows_path) {
        FILE *o = fopen(shows_path, "w");
        if (!o) {
            perror(shows_path);
            return 1;
        }
        char line[256];
        for (int i = 0; i < out.count / 3; i++) {
            hs_format_edit(&out.shows[i], line, sizeof line);
            fprintf(o, "%s\n", line);
        }
        fclose(o);
    }
    hs_free(&out);
    free(edits);
    free(v);
    return 0;
}
