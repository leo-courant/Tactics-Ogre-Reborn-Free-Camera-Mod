/* hstest: run the mod's Hidden Sides generator (mod/src/hidden_sides.c) natively
 * on a map's vertex block, as dumped by `tools/mapfile/bgmap.py dump`.
 *
 *   hstest VERTS.bin                 one line of stats
 *   hstest VERTS.bin NEW.bin [MODE]  also write the new vertices (same 36-byte layout)
 *
 * MODE: on (default) as the mod draws them; t16 with ticket 16's structure backs
 * (a castle back mirrors its whole front); t13 with ticket 13's textures and
 * light; farlight with today's textures but the far side's light.
 *
 * Build and run with tools/hstest/run.sh. Analysis tool only. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../../mod/src/hidden_sides.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: hstest VERTS.bin [NEW.bin]\n");
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) {
        perror(argv[1]);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    int count = (int)(size / 36);
    hs_vertex *v = malloc((size_t)size + 1);
    if (!v || fread(v, 36, (size_t)count, f) != (size_t)count) {
        fprintf(stderr, "read failed\n");
        return 1;
    }
    fclose(f);

    const char *mode = argc > 3 ? argv[3] : "on";
    int flags = !strcmp(mode, "t13") ? 0 : !strcmp(mode, "t16") ? HS_MATCH_EDGES : HS_MATCH_EDGES | HS_PLAIN_CASTLE;
    int lit_here = strcmp(mode, "t13") && strcmp(mode, "farlight");
    clock_t t0 = clock();
    hs_faces out;
    int rc = hs_build(v, count, flags, &out);
    double ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;
    if (rc < 0) {
        fprintf(stderr, "hs_build failed\n");
        return 1;
    }
    hs_update_colours(v, &out, lit_here);
    int gs, gn;
    hs_group_range(&out, 0, count, &gs, &gn);
    printf("%s vertices %d new %d (in group range %d) planes %d pieces %d covered %d no_source %d "
           "fallback %d  misfit %d feature %d resourced %d earth %d  %.1f ms\n",
           argv[1], count, out.count, gn, out.stats.planes, out.stats.pieces, out.stats.covered,
           out.stats.no_source, out.stats.fallback, out.stats.misfit, out.stats.feature, out.stats.resourced, out.stats.earth, ms);
    if (argc > 2) {
        FILE *o = fopen(argv[2], "wb");
        if (!o || fwrite(out.v, 36, (size_t)out.count, o) != (size_t)out.count) {
            perror(argv[2]);
            return 1;
        }
        fclose(o);
    }
    hs_free(&out);
    free(v);
    return 0;
}
