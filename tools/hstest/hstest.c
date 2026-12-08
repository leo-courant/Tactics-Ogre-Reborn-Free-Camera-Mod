/* hstest: run the mod's Hidden Sides generator (mod/src/hidden_sides.c) natively
 * on a map's vertex block, as dumped by `tools/mapfile/bgmap.py dump`.
 *
 *   hstest [OPTIONS] VERTS.bin                 one line of stats
 *   hstest [OPTIONS] VERTS.bin NEW.bin [MODE [EDITS.txt|- [SHOWS.txt]]]
 *                                    also write the new vertices (same 36-byte layout)
 *
 * OPTIONS (ticket 34, a floating map's base):
 *   -c CUTOUT.bin  the atlas's cut-out mask (HS_CUTOUT_BYTES, tools/editor/meshes.py cutout)
 *   -0 NEW0.bin    write the new vertices the Default View draws (no front faces, no lids)
 *   -H HIDE.txt    write the mesh's triangles a turned view leaves out, one number a line
 *   -T TURNED.bin  write one byte per new triangle: 1 if only a turned view draws it
 *   -B BASE.txt    ticket 48: write each cell of the base, one line each (with SHOWS only, as the
 *                  editor runs it): x z top bottom low own cut deep, heights in steps (own: nan if
 *                  none; deep, ticket 60: nan where foot lines don't apply; see hs_base_cell in
 *                  mod/src/hidden_sides.h)
 * NEW.bin holds what a turned view draws.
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

static void write_file(const char *path, const void *data, size_t size)
{
    FILE *o = fopen(path, "wb");
    if (!o || (size && fwrite(data, 1, size, o) != size)) {
        perror(path);
        exit(1);
    }
    fclose(o);
}

int main(int argc, char **argv)
{
    const char *cutout_path = NULL, *new0_path = NULL, *hide_path = NULL, *turned_path = NULL, *base_path = NULL;
    while (argc > 2 && argv[1][0] == '-' && argv[1][1] && !argv[1][2]) {
        char o = argv[1][1];
        if (o == 'c')
            cutout_path = argv[2];
        else if (o == '0')
            new0_path = argv[2];
        else if (o == 'H')
            hide_path = argv[2];
        else if (o == 'T')
            turned_path = argv[2];
        else if (o == 'B')
            base_path = argv[2];
        else
            break;
        argv += 2, argc -= 2;
    }
    if (argc < 2) {
        fprintf(stderr, "usage: hstest [-c CUTOUT.bin] [-0 NEW0.bin] [-H HIDE.txt] [-T TURNED.bin] [-B BASE.txt] VERTS.bin "
                        "[NEW.bin [MODE [EDITS.txt|- [SHOWS.txt]]]]\n");
        return 2;
    }
    uint8_t *cutout = NULL;
    if (cutout_path) {
        long csize;
        cutout = (uint8_t *)slurp(cutout_path, &csize);
        if (csize != HS_CUTOUT_BYTES) {
            fprintf(stderr, "%s: %ld bytes, not a cut-out mask (%d)\n", cutout_path, csize, HS_CUTOUT_BYTES);
            return 1;
        }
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
        int meshes, matched, bad;
        nedits = hs_parse_edits(text, count, hs_mesh_sum(v, count), &edits, &meshes, &matched, NULL, &bad);
        if (nedits < 0) {
            fprintf(stderr, "%s:%d: not an edit\n", argv[4], bad);
            return 1;
        }
        if (meshes && !matched)
            fprintf(stderr, "%s: edits for another mesh\n", argv[4]);
        free(text);
    }
    const char *shows_path = argc > 5 ? argv[5] : NULL;
    if (shows_path)
        flags |= HS_RECORD_TILES;

    clock_t t0 = clock();
    hs_faces out;
    int rc = hs_build_full(v, count, flags, edits, nedits, cutout, &out);
    double ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;
    if (rc < 0) {
        fprintf(stderr, "hs_build failed\n");
        return 1;
    }
    hs_update_colours(v, &out, lit_here);
    int gs, gn;
    hs_group_range(&out, 0, count, &gs, &gn);
    printf("%s vertices %d new %d (in group range %d) planes %d pieces %d covered %d no_source %d "
           "fallback %d  misfit %d feature %d resourced %d earth %d seethrough %d opened %d  %.1f ms  mesh %d %08x  "
           "floating %d cutout %d turned-only %d hidden %d",
           argv[1], count, out.count, gn, out.stats.planes, out.stats.pieces, out.stats.covered,
           out.stats.no_source, out.stats.fallback, out.stats.misfit, out.stats.feature, out.stats.resourced,
           out.stats.earth, out.stats.seethrough, out.stats.opened, ms, count, hs_mesh_sum(v, count), out.floating, out.cutout_used,
           (out.count - out.count0) / 3, out.hidden_count);
    if (argc > 4 && strcmp(argv[4], "-"))
        printf("  edits %d applied %d missed %d cuts %d", nedits, out.edited, out.missed, out.cuts);
    printf("\n");
    if (argc > 2)
        write_file(argv[2], out.v, 36 * (size_t)out.count);
    if (new0_path)
        write_file(new0_path, out.v0, 36 * (size_t)out.count0);
    if (turned_path) {
        unsigned char *t = calloc((size_t)out.count / 3 + 1, 1);
        if (out.turned)
            memcpy(t, out.turned, (size_t)out.count / 3);
        write_file(turned_path, t, (size_t)out.count / 3);
        free(t);
    }
    if (hide_path) {
        FILE *o = fopen(hide_path, "w");
        if (!o) {
            perror(hide_path);
            return 1;
        }
        for (int t = 0; out.hidden && t < count / 3; t++)
            if (out.hidden[t])
                fprintf(o, "%d\n", t);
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
    if (base_path) {
        FILE *o = fopen(base_path, "w");
        if (!o) {
            perror(base_path);
            return 1;
        }
        for (int i = 0; i < out.base_cells; i++) {
            const hs_base_cell *b = &out.base[i];
            fprintf(o, "%d %d %.3f %.3f %.3f %.3f %.3f %.3f\n", b->x, b->z, b->top, b->bot, b->low, b->own, b->cut, b->deep);
        }
        fclose(o);
    }
    hs_free(&out);
    free(edits);
    free(cutout);
    free(v);
    return 0;
}
