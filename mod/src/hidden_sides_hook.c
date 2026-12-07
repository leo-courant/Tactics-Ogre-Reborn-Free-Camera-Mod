/* Hidden Sides in the game: the hook that draws them (ADR 0003, ticket 13).
 *
 * The map render function (RVA 0x37cf30 in the analysis copy) records, for
 * each group of the map mesh, a "set vertex pointer" command into the CPU copy
 * of the mesh, then a draw command. The renderer later copies those vertices
 * into its shared vertex ring and draws them (docs/battle-maps.md).
 *
 * We redirect that draw call (RVA 0x37d6d6). Our replacement records the
 * game's draw as before, then one more vertex pointer and draw for the Hidden
 * Sides whose texture comes from that group, under the group's own texture,
 * shader and state. The first time a mesh is seen, its Hidden Sides are built
 * from it (hidden_sides.c); every frame, their colours are copied from the
 * mesh so the game's lighting animation carries over. Nothing is written into
 * the game's data.
 *
 * Ticket 34, a floating map's base: on a turned view (yaw_view_degrees not 0,
 * mid-turn included) the group is drawn without the game's triangles the base
 * replaces (a packed copy of the others, refreshed each frame for the colours)
 * and with all the new faces; at 0 the game's group whole and the new faces
 * the Default View always drew. A floating map takes up to a second and a half
 * to build, so every map is built on a worker thread from a copy of its mesh:
 * until it is done the game's own mesh is drawn alone, which at 0 is the same
 * picture (every new face there points away from the stock camera).
 *
 * At the call, the game holds the mesh descriptor in r14 and the group's first
 * vertex in r13d (both callee-saved). A small assembly stub stores them before
 * jumping to the C hook. The call's rel32 can only reach +-2 GB, so it points
 * at a jump placed next to the exe, which goes on to the stub in this DLL.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "blend_probe.h"
#include "hidden_sides.h"
#include "hidden_sides_hook.h"
#include "hook.h"
#include "log.h"
#include "scan.h"
#include "yaw.h"

/* The map mesh's group draw on the CPU path: load the vertex block, set the
 * vertex pointer (call at +0x1c), draw a triangle list of the group's count
 * (call at +0x2c). RVA 0x37d6aa in the analysis copy. Unique in .text. */
static const char GROUP_DRAW_PATTERN[] =
    "4D 63 46 08 4D 03 C6 41 8B 40 08 41 0F AF C5 41 8B 50 0C 49 03 C0 48 03 D0 "
    "48 8B CF E8 ?? ?? ?? ?? 44 8B 03 BA 03 00 00 00 48 8B CF E8 ?? ?? ?? ??";
#define SET_VPTR_CALL 0x1c
#define DRAW_CALL 0x2c

/* Ticket 34: the renderer's shared vertex ring. Every draw's vertices are
 * copied into it (0x1400809c0 in the analysis copy): where they don't fit after
 * the last draw it starts again at 0, and nothing checks that one draw fits at
 * all. The copy routine (0x14006eee0) takes the render device from a global,
 * or this static one (the lea at +0); the ring is at +0x10b0: its size in
 * bytes, then the next free byte. Only read, to keep each of our draws well
 * inside it. */
static const char RING_DEVICE_PATTERN[] =
    "48 8D 35 ?? ?? ?? ?? 48 89 35 ?? ?? ?? ?? 44 0F B7 47 30 44 0F AF 47 04 48 8B 57 10 48 8D 9E F8 10 00 00";
#define RING_OFFSET 0x10b0
static const volatile uint32_t *ring; /* size, next free byte; NULL if not found */

/* Ticket 34: the render device's frame allocator. When the recorded commands
 * are played to the device (0x14016a110), a draw with the same state and kind
 * of primitive as the one before it is merged into it: both draws' vertices are
 * copied into a new buffer from a per-frame allocator (0x14018b280; the global
 * at 0x140f6c030, +0x1d8, two halves of 17 MB measured in the game). The old
 * buffer stays used until the frame ends, so a group drawn as k pieces costs
 * the allocator k copies of its growing run, and an allocation that fails is
 * written to anyway: the game crashed so on bg111_05 (277k new vertices, three
 * pieces, 12 MB merged). A draw of no vertices of another kind (topology 2,
 * a line strip) between two pieces stops the merge: each piece then costs only
 * its own vertices. A stock frame of a Battle uses about 1.6 MB of it. */
#define BREAK_TOPOLOGY 2
#define BREAK_FROM (16 * 1024) /* vertices: smaller runs merge as before (ground maps unchanged) */
#define FRAME_BUDGET (12 << 20) /* bytes of new vertices a frame may draw; more falls back to v0 */

typedef void (*set_vptr_fn)(void *cmd, const void *vertices);
typedef void (*draw_fn)(void *cmd, int topology, int count);
static set_vptr_fn set_vptr;
static draw_fn draw;

/* Written by the stub, read by hs_draw_hook. Only the game's render thread
 * runs this code. */
void *hs_reg_desc;
int hs_reg_first;
void hs_draw_hook(void *cmd, int topology, int count);

__asm__(".text\n"
        ".globl hs_draw_stub\n"
        "hs_draw_stub:\n"
        "    movq %r14, hs_reg_desc(%rip)\n"
        "    movl %r13d, hs_reg_first(%rip)\n"
        "    jmp hs_draw_hook\n");
void hs_draw_stub(void);

/* Analysis switch: memscan finds the marker and sets `on` to compare in one
 * session (tools/memscan/hs.py). Not a player setting. 0 = off, else bit 0 on;
 * HS_T13_TEXTURES and HS_FAR_LIGHT bring back ticket 13's choices,
 * HS_T16_STRUCTURES ticket 16's castle backs (the whole front mirrored). */
#define HS_T13_TEXTURES 2
#define HS_FAR_LIGHT 4
#define HS_T16_STRUCTURES 8
#define HS_NO_EDITS 16 /* ticket 19: the generator alone, without the user's painted tiles */
static volatile struct {
    char marker[16];
    uint32_t on;
} hs_switch = {"TORFC-HS-SWITCH", 1};

/* Ticket 21 and 34: the triangles a turned view draws (the game's kept ones and
 * the new faces), by the grid cell (one unit) their footprint overlaps, so a
 * glow's ray toward the eye tests only those along its way. */
typedef struct {
    float x0, z0, ytop; /* the grid's corner; the highest point of any triangle */
    int w, d;
    int *start; /* w*d+1 */
    int *idx;   /* >= 0: a triangle of the mesh; < 0: -1 - a new triangle */
} ray_grid;

/* Built Hidden Sides, per mesh. Kept a while after their map is gone, because
 * the renderer may still be playing a command list that points into them. */
typedef struct {
    const hs_vertex *mesh;
    int count;
    uint32_t sum;
    ULONGLONG last_used;
    int flags; /* hs_build flags it was built with, and EDITS_ON if the user's edits were applied */
    volatile LONG state; /* BUILDING, then READY or NOTHING (a story room, or the build failed) */
    hs_vertex *copy;     /* the mesh as it was when first seen: what the worker builds from */
    hs_faces faces;
    hs_vertex *kept;     /* ticket 34: per vertex of the mesh, room for a group's kept triangles, packed */
    uint32_t *colours;   /* the mesh's colours when the new faces were last lit */
    int lit_view;        /* which view's faces were lit with them: 0, 1 turned, -1 none yet */
    int lit_mode;
    ray_grid grid;
    /* The per-frame cost, logged once per view after COST_FRAMES frames there: frames seen,
       frames re-lit, and the time spent re-lighting and packing the kept triangles. */
    int over_budget; /* ticket 34: the turned view's new faces exceed FRAME_BUDGET: it draws v0, as at 0 */
    int cost_frames[2], cost_relit[2], cost_logged[2];
    LONGLONG cost_ticks[2];
    hs_vertex *probe_buf; /* ticket 66's probe: the faces it keeps, then the window's */
    size_t probe_cap;
} mesh_entry;
#define COST_FRAMES 600
#define BUILDING 1
#define READY 2
#define NOTHING 3

#define MAX_MESHES 8
#define KEEP_MS 10000
static mesh_entry meshes[MAX_MESHES];
static mesh_entry *current;
static volatile LONG worker_busy; /* one build at a time: hidden_sides.c keeps scratch in statics */

/* Analysis (ticket 19): with TORFC_DUMP_MESHES set in the game's environment,
 * each mesh built is written next to the DLL as tor-free-camera-mesh-COUNT-SUM.bin
 * (the vertex block, 36 bytes a vertex), to compare with the map files offline. */
static void dump_mesh(const hs_vertex *mesh, int count, uint32_t sum)
{
    wchar_t name[64], path[MAX_PATH];
    if (!GetEnvironmentVariableW(L"TORFC_DUMP_MESHES", NULL, 0))
        return;
    wsprintfW(name, L"tor-free-camera-mesh-%d-%08x.bin", count, sum);
    if (!mod_file_path(name, path, MAX_PATH))
        return;
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD wrote;
    WriteFile(h, mesh, (DWORD)count * (DWORD)sizeof *mesh, &wrote, NULL);
    CloseHandle(h);
}

/* The user's painted tiles (ticket 19): tor-free-camera-edits\*.txt next to the
 * DLL, one file per map, made with tools/editor. Each names the mesh it was
 * painted on (vertex count and hs_mesh_sum), or several when one map comes as
 * several meshes (ticket 24), which is how a loaded mesh finds its file. The folder is read again whenever a mesh is built (once per map),
 * so a changed file takes effect at the next map, or on switching hs.py modes.
 *
 * Story rooms (ticket 40): the folder's story-rooms.txt, written at install by
 * tools/editor/meshes.py, names under a `story room` mark the meshes the game
 * draws as a painted picture over a stand-in mesh. Those get no Hidden Sides and
 * no painted tiles, in every hs.py mode: the game draws them as it does
 * without the mod.
 *
 * Cut-out masks (tickets 34 and 46): cutout-COUNT-SUM.bin in the same folder,
 * written at install for each mesh whose new faces depend on it: the floating
 * maps', and those where a wall would otherwise take a see-through tile
 * (hidden_sides.h, HS_CUTOUT_BYTES). */
#define EDITS_ON 0x100
#define EDITS_DIR L"tor-free-camera-edits"

static char *read_file(const wchar_t *path, DWORD *len)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    LARGE_INTEGER size;
    char *text = NULL;
    DWORD got;
    if (GetFileSizeEx(h, &size) && size.QuadPart < (16 << 20) && (text = malloc((size_t)size.QuadPart + 1)) &&
        ReadFile(h, text, (DWORD)size.QuadPart, &got, NULL) && got == (DWORD)size.QuadPart)
        text[got] = 0, *len = got;
    else
        free(text), text = NULL;
    CloseHandle(h);
    return text;
}

static char *read_text(const wchar_t *path)
{
    DWORD len;
    return read_file(path, &len);
}

/* The mesh's cut-out mask, or NULL. Free the result. */
static uint8_t *find_cutout(int count, uint32_t sum, wchar_t *file, int file_size)
{
    wchar_t name[64], path[MAX_PATH];
    wsprintfW(name, L"cutout-%d-%08x.bin", count, sum);
    lstrcpynW(file, name, file_size);
    if (!mod_file_path(EDITS_DIR L"\\", path, MAX_PATH - 64))
        return NULL;
    lstrcatW(path, name);
    DWORD len = 0;
    char *b = read_file(path, &len);
    if (b && len != HS_CUTOUT_BYTES) {
        log_line("hidden sides: %ls is %lu bytes, not a cut-out mask; ignored", name, (unsigned long)len);
        free(b), b = NULL;
    }
    return (uint8_t *)b;
}

/* The edits painted on this mesh, or NULL (*n = 0). Free the result. *story is
 * set if a file with the story room mark names the mesh; then there are no
 * edits, and file names that file. */
static hs_edit *find_edits(int count, uint32_t sum, int *n, int *story, wchar_t *file, int file_size)
{
    wchar_t pattern[MAX_PATH], path[MAX_PATH], story_file[104];
    *n = 0, *story = 0;
    file[0] = 0;
    if (!mod_file_path(EDITS_DIR L"\\*.txt", pattern, MAX_PATH))
        return NULL;
    WIN32_FIND_DATAW fd;
    HANDLE find = FindFirstFileW(pattern, &fd);
    if (find == INVALID_HANDLE_VALUE)
        return NULL;
    hs_edit *found = NULL;
    do {
        if (lstrlenW(fd.cFileName) > 100 || !mod_file_path(EDITS_DIR L"\\", path, MAX_PATH - 104))
            continue;
        lstrcatW(path, fd.cFileName);
        char *text = read_text(path);
        if (!text)
            continue;
        hs_edit *e;
        int meshes, matched, story_room, bad;
        int ne = hs_parse_edits(text, count, sum, &e, &meshes, &matched, &story_room, &bad);
        free(text);
        if (ne < 0) {
            if (bad)
                log_line("hidden sides: %ls line %d is not an edit; file skipped", fd.cFileName, bad);
            continue;
        }
        if (matched && story_room) {
            if (!*story)
                lstrcpynW(story_file, fd.cFileName, 104);
            *story = 1;
            free(e);
        } else if (matched && !found) {
            found = e, *n = ne;
            lstrcpynW(file, fd.cFileName, file_size);
        } else {
            free(e);
        }
    } while (FindNextFileW(find, &fd));
    FindClose(find);
    if (*story) {
        free(found), found = NULL, *n = 0;
        lstrcpynW(file, story_file, file_size);
    }
    return found;
}

static void grid_free(ray_grid *g)
{
    free(g->start), free(g->idx);
    memset(g, 0, sizeof *g);
}

static const hs_vertex *grid_tri(const mesh_entry *m, int ref)
{
    return ref >= 0 ? &m->copy[3 * ref] : &m->faces.v[3 * (-1 - ref)];
}

/* The ray grid over what a turned view draws. Returns 0 if out of memory. */
static int grid_build(mesh_entry *m)
{
    ray_grid *g = &m->grid;
    int nt = m->count / 3, nn = m->faces.count / 3, tot = nt + nn;
    float x0 = INFINITY, z0 = INFINITY, x1 = -INFINITY, z1 = -INFINITY, ytop = -INFINITY;
    for (int r = 0; r < tot; r++) {
        const hs_vertex *v = grid_tri(m, r < nt ? r : -1 - (r - nt));
        for (int j = 0; j < 3; j++)
            x0 = fminf(x0, v[j].pos[0]), x1 = fmaxf(x1, v[j].pos[0]), z0 = fminf(z0, v[j].pos[2]),
            z1 = fmaxf(z1, v[j].pos[2]), ytop = fmaxf(ytop, v[j].pos[1]);
    }
    if (!(x1 >= x0) || !(z1 >= z0) || x1 - x0 > 4096 || z1 - z0 > 4096)
        return 0;
    g->x0 = floorf(x0) - 1, g->z0 = floorf(z0) - 1, g->ytop = ytop;
    g->w = (int)(x1 - g->x0) + 2, g->d = (int)(z1 - g->z0) + 2;
    int nc = g->w * g->d;
    if (!(g->start = calloc((size_t)nc + 1, sizeof(int))))
        return 0;
    int *fill = NULL;
    for (int pass = 0; pass < 2; pass++) {
        for (int r = 0; r < tot; r++) {
            int ref = r < nt ? r : -1 - (r - nt);
            if (ref >= 0 && m->faces.hidden && m->faces.hidden[ref])
                continue;
            const hs_vertex *v = grid_tri(m, ref);
            float a0 = fminf(v[0].pos[0], fminf(v[1].pos[0], v[2].pos[0])), a1 = fmaxf(v[0].pos[0], fmaxf(v[1].pos[0], v[2].pos[0]));
            float b0 = fminf(v[0].pos[2], fminf(v[1].pos[2], v[2].pos[2])), b1 = fmaxf(v[0].pos[2], fmaxf(v[1].pos[2], v[2].pos[2]));
            int cx0 = (int)floorf(a0 - g->x0 - 1e-3f), cx1 = (int)floorf(a1 - g->x0 + 1e-3f);
            int cz0 = (int)floorf(b0 - g->z0 - 1e-3f), cz1 = (int)floorf(b1 - g->z0 + 1e-3f);
            for (int z = cz0 < 0 ? 0 : cz0; z <= cz1 && z < g->d; z++)
                for (int x = cx0 < 0 ? 0 : cx0; x <= cx1 && x < g->w; x++) {
                    if (!pass)
                        g->start[z * g->w + x + 1]++;
                    else
                        g->idx[g->start[z * g->w + x] + fill[z * g->w + x]++] = ref;
                }
        }
        if (!pass) {
            for (int i = 0; i < nc; i++)
                g->start[i + 1] += g->start[i];
            g->idx = malloc(sizeof(int) * (size_t)(g->start[nc] + 1));
            fill = calloc((size_t)nc + 1, sizeof(int));
            if (!g->idx || !fill) {
                free(fill);
                grid_free(g);
                return 0;
            }
        }
    }
    free(fill);
    return 1;
}

/* The worker: builds the Hidden Sides of slot->copy. */
static DWORD WINAPI build_worker(void *arg)
{
    mesh_entry *slot = arg;
    int count = slot->count, flags = slot->flags;
    uint32_t sum = slot->sum;
    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    int nedits = 0, story = 0;
    wchar_t file[104], cut_file[64];
    hs_edit *edits = find_edits(count, sum, &nedits, &story, file, 104);
    LONG done = NOTHING;
    if (story) {
        dump_mesh(slot->copy, count, sum);
        log_line("hidden sides: mesh %p (%d vertices, key %d %08x): a story room (%ls): drawn as the game draws it, "
                 "no Hidden Sides built, no painted tiles applied",
                 (void *)slot->mesh, count, count, sum, file);
        goto out; /* draws nothing, and isn't looked up again for this mesh */
    }
    if (!(flags & EDITS_ON))
        free(edits), edits = NULL, nedits = 0;
    uint8_t *cutout = find_cutout(count, sum, cut_file, 64);
    int rc = hs_build_full(slot->copy, count, flags & ~EDITS_ON, edits, nedits, cutout, &slot->faces);
    free(cutout);
    QueryPerformanceCounter(&t1);
    double ms = 1000.0 * (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
    const hs_faces *hf = &slot->faces;
    const hs_stats *st = &hf->stats;
    if (rc < 0) {
        log_line("hidden sides: mesh %p (%d vertices): build failed (out of memory)", (void *)slot->mesh, count);
        goto out; /* draws nothing, and isn't retried for this mesh */
    }
    if (hf->hidden_count && !(slot->kept = malloc(sizeof(hs_vertex) * (size_t)count))) {
        log_line("hidden sides: mesh %p (%d vertices): out of memory for the turned view", (void *)slot->mesh, count);
        hs_free(&slot->faces);
        goto out;
    }
    slot->over_budget = (double)hf->count * sizeof(hs_vertex) > FRAME_BUDGET;
    int grid = !slot->over_budget && grid_build(slot);
    dump_mesh(slot->copy, count, sum);
    log_line("hidden sides: mesh %p (%d vertices, key %d %08x, flags %d): %d new vertices, %d pieces (%d borrowed a "
             "neighbour's texture, %d dropped with no face behind them, %d of %d far-side tiles replaced: "
             "%d painted for other edges, %d a castle front's one-off tiles), %.1f ms on the worker thread; "
             "vertex ring %u bytes",
             (void *)slot->mesh, count, count, sum, flags, hf->count, st->pieces, st->fallback, st->no_source - st->fallback,
             st->resourced, st->misfit + st->feature, st->misfit, st->feature, ms, ring ? (unsigned)ring[0] : 0u);
    if (slot->over_budget)
        log_line("hidden sides: the turned view's %d new vertices (%.1f MB a frame) are more than the game's frame "
                 "allocator leaves room for (%d MB): drawn as at the Default View, without the floating base",
                 hf->count, hf->count * (double)sizeof(hs_vertex) / 1048576.0, FRAME_BUDGET >> 20);
    if (hf->floating)
        log_line("hidden sides: a floating map (ticket 34): base built%ls; a turned view draws %d new vertices "
                 "and leaves out %d of the game's %d triangles, the Default View draws %d new vertices%s",
                 hf->cutout_used ? L"" : L" without a cut-out mask (none found: run make install)", hf->count,
                 hf->hidden_count, count / 3, hf->count0, grid ? "" : "; no ray grid (out of memory): glows always shown");
    if (st->seethrough)
        log_line("hidden sides: %d wall pieces took a solid tile in place of a see-through one (ticket 46, %ls)",
                 st->seethrough, cut_file);
    if (st->opened)
        log_line("hidden sides: %d wall samples opened: their foot goes down past an invisible top or an overhang "
                 "(ticket 46, round 2, %ls)",
                 st->opened, cut_file);
    if (nedits)
        log_line("hidden sides: %ls: %d painted tiles and %d cuts of the base applied (ticket 48), %d found no new face",
                 file, hf->edited - hf->cuts, hf->cuts, hf->missed);
    done = READY;
out:
    free(edits);
    InterlockedExchange(&slot->state, done);
    InterlockedExchange(&worker_busy, 0);
    return 0;
}

static void slot_free(mesh_entry *m)
{
    if (m->state == READY)
        hs_free(&m->faces);
    free(m->copy), free(m->kept), free(m->colours), free(m->probe_buf);
    grid_free(&m->grid);
    memset(m, 0, sizeof *m);
}

static mesh_entry *find_or_build(const hs_vertex *mesh, int count, int flags)
{
    uint32_t sum = hs_mesh_sum(mesh, count);
    ULONGLONG now = GetTickCount64();
    for (int i = 0; i < MAX_MESHES; i++)
        if (meshes[i].mesh == mesh && meshes[i].count == count && meshes[i].sum == sum && meshes[i].flags == flags) {
            meshes[i].last_used = now;
            return &meshes[i];
        }
    if (worker_busy)
        return NULL; /* one build at a time; try again next frame */
    mesh_entry *slot = NULL;
    for (int i = 0; i < MAX_MESHES && !slot; i++)
        if (!meshes[i].mesh || (now - meshes[i].last_used > KEEP_MS && meshes[i].state != BUILDING))
            slot = &meshes[i];
    if (!slot)
        return NULL; /* everything in use; try again next frame */
    slot_free(slot);
    slot->mesh = mesh, slot->count = count, slot->sum = sum, slot->last_used = now, slot->flags = flags;
    slot->lit_view = -1;
    slot->copy = malloc(sizeof *slot->copy * (size_t)count);
    slot->colours = malloc(sizeof *slot->colours * (size_t)count);
    if (!slot->copy || !slot->colours) {
        log_line("hidden sides: mesh %p (%d vertices): out of memory for its copy", (void *)mesh, count);
        slot->state = NOTHING;
        return slot;
    }
    memcpy(slot->copy, mesh, sizeof *slot->copy * (size_t)count);
    slot->state = BUILDING;
    worker_busy = 1;
    HANDLE h = CreateThread(NULL, 0, build_worker, slot, 0, NULL);
    if (!h) {
        log_line("hidden sides: mesh %p: no worker thread (error %lu); built here instead", (void *)mesh, GetLastError());
        build_worker(slot);
    } else {
        SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL);
        CloseHandle(h);
    }
    return slot;
}

/* Lights the new faces the frame draws, when the mesh's colours (which the game
 * animates) have changed since they were last lit, or the view or mode has. */
static int refresh_colours(mesh_entry *m, const hs_vertex *mesh, int turned, int mode)
{
    int same = m->lit_view == turned && m->lit_mode == mode;
    for (int i = 0; i < m->count; i++)
        if (m->colours[i] != mesh[i].colour)
            same = 0, m->colours[i] = mesh[i].colour;
    if (same)
        return 0;
    hs_update_view_colours(mesh, &m->faces, !(mode & HS_FAR_LIGHT), turned);
    m->lit_view = turned, m->lit_mode = mode;
    return 1;
}

/* Adds the ticks since t0 to the view's cost; relit >= 0 on a frame's first
 * group, which counts the frame (relit: its new faces were re-lit). */
static void count_cost(mesh_entry *m, int turned, int relit, LARGE_INTEGER t0)
{
    LARGE_INTEGER t1, f;
    QueryPerformanceCounter(&t1);
    m->cost_ticks[turned] += t1.QuadPart - t0.QuadPart;
    if (relit < 0)
        return;
    m->cost_relit[turned] += relit;
    if (++m->cost_frames[turned] < COST_FRAMES || m->cost_logged[turned])
        return;
    m->cost_logged[turned] = 1;
    QueryPerformanceFrequency(&f);
    log_line("hidden sides: mesh %p, %ls: over %d frames, new faces re-lit on %d, %.3f ms a frame on average "
             "(re-lighting, comparing the colours%ls)",
             (void *)m->mesh, turned ? L"turned view" : L"Default View", m->cost_frames[turned], m->cost_relit[turned],
             1000.0 * (double)m->cost_ticks[turned] / (double)f.QuadPart / m->cost_frames[turned],
             turned && m->faces.hidden ? L", packing the kept triangles" : L"");
}

/* Draws n vertices from v, in pieces each well inside the vertex ring; a
 * large run with a merge stop before each piece (BREAK_TOPOLOGY above). */
static void draw_vertices(void *cmd, const hs_vertex *v, int n)
{
    int most = n;
    if (ring && ring[0] >= 64 * sizeof(hs_vertex))
        most = (int)(ring[0] / 8 / (3 * sizeof(hs_vertex))) * 3;
    for (int done = 0; done < n; done += most) {
        set_vptr(cmd, v + done);
        if (n >= BREAK_FROM)
            draw(cmd, BREAK_TOPOLOGY, 0);
        draw(cmd, 3, n - done < most ? n - done : most);
    }
}

/* Ticket 66's probe (blend_probe.c): the group and its new faces without the
 * window's faces, then those under the probe's state. Returns 0 if it could
 * not (out of memory): the group is then drawn as usual. */
static int probe_draw(void *cmd, mesh_entry *m, const hs_vertex *mesh, int first, int count, int turned)
{
    int view = turned && !m->over_budget;
    const hs_vertex *nv;
    int nn;
    hs_view_range(&m->faces, view, first, count, &nv, &nn);
    size_t need = (size_t)count + (size_t)(nn > 0 ? nn : 0);
    if (m->probe_cap < need) {
        free(m->probe_buf);
        m->probe_buf = malloc(2 * need * sizeof(hs_vertex));
        m->probe_cap = m->probe_buf ? need : 0;
        if (!m->probe_buf)
            return 0;
    }
    hs_vertex *keep = m->probe_buf, *see = m->probe_buf + m->probe_cap;
    int nk = 0, ns = 0;
    for (int t = first / 3; t < (first + count) / 3; t++) {
        if (view && m->faces.hidden && m->faces.hidden[t])
            continue;
        const hs_vertex *tri = mesh + 3 * t;
        if (blend_probe_selects(tri))
            memcpy(see + ns, tri, 3 * sizeof *see), ns += 3;
        else
            memcpy(keep + nk, tri, 3 * sizeof *keep), nk += 3;
    }
    for (int i = 0; i + 2 < nn; i += 3) {
        if (blend_probe_selects(nv + i))
            memcpy(see + ns, nv + i, 3 * sizeof *see), ns += 3;
        else
            memcpy(keep + nk, nv + i, 3 * sizeof *keep), nk += 3;
    }
    if (nk > 0)
        draw_vertices(cmd, keep, nk);
    blend_probe_begin(cmd, ns);
    if (ns > 0 && blend_probe_pass() != 1)
        draw_vertices(cmd, see, ns);
    blend_probe_end(cmd);
    return 1;
}

void hs_draw_hook(void *cmd, int topology, int count)
{
    /* The vertex block, exactly as the game reads it at the pattern. */
    const uint8_t *desc = hs_reg_desc;
    const uint8_t *block = desc + *(const int32_t *)(desc + 8);
    const uint32_t *hdr = (const uint32_t *)block;
    if (!hs_switch.on || hdr[2] != sizeof(hs_vertex) || hdr[1] % 3 || hdr[1] == 0 || hdr[1] > 3000000) {
        draw(cmd, topology, count);
        return;
    }
    const hs_vertex *mesh = (const hs_vertex *)(block + hdr[3]);
    int first = hs_reg_first;
    int turned = yaw_view_degrees() != 0.0f;

    uint32_t mode = hs_switch.on;
    int relit = -1;
    LARGE_INTEGER t0;
    QueryPerformanceCounter(&t0);
    if (first == 0) { /* the mesh's first group: once a frame */
        int flags = mode & HS_T13_TEXTURES ? 0 : HS_MATCH_EDGES | (mode & HS_T16_STRUCTURES ? 0 : HS_PLAIN_CASTLE);
        if (flags == (HS_MATCH_EDGES | HS_PLAIN_CASTLE) && !(mode & HS_NO_EDITS))
            flags |= EDITS_ON; /* the user's edits are painted on today's generator only */
        current = find_or_build(mesh, (int)hdr[1], flags);
        if (current && current->state == READY)
            relit = refresh_colours(current, mesh, turned && !current->over_budget, (int)mode);
    }
    mesh_entry *m = current;
    int ready = m && m->state == READY && m->mesh == mesh;

    if (ready && topology == 3 && first >= 0 && count > 0 && first + count <= m->count && blend_probe_on() &&
        probe_draw(cmd, m, mesh, first, count, turned))
        return;

    /* The game's group: on a turned view, without the triangles the base replaces. */
    if (ready && turned && !m->over_budget && m->faces.hidden && topology == 3 && first >= 0 && count > 0 && first + count <= m->count) {
        hs_vertex *out = m->kept + first;
        int n = 0;
        for (int t = first / 3; t < (first + count) / 3; t++)
            if (!m->faces.hidden[t])
                memcpy(out + n, mesh + 3 * t, 3 * sizeof *out), n += 3;
        count_cost(m, turned, relit, t0);
        if (n > 0) {
            set_vptr(cmd, out);
            draw(cmd, topology, n);
        }
    } else {
        if (ready)
            count_cost(m, turned, relit, t0);
        draw(cmd, topology, count);
    }
    if (!ready)
        return;
    const hs_vertex *v;
    int n;
    hs_view_range(&m->faces, turned && !m->over_budget, first, count, &v, &n);
    if (n > 0)
        draw_vertices(cmd, v, n);
}

/* Möller-Trumbore on one triangle, counting only a face turned toward d (one
 * the game draws for a viewer there) and hits beyond a small start offset. */
static int tri_blocks(const hs_vertex *v, const float p[3], const float d[3])
{
    const float *n = v[0].nrm;
    if (n[0] * d[0] + n[1] * d[1] + n[2] * d[2] <= 0.0f)
        return 0;
    const float *a = v[0].pos, *b = v[1].pos, *c = v[2].pos;
    float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    float h[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
    float det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
    if (det > -1e-8f && det < 1e-8f)
        return 0;
    float inv = 1.0f / det, s[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
    float u = inv * (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]);
    if (u < 0.0f || u > 1.0f)
        return 0;
    float q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
    float w = inv * (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]);
    if (w < 0.0f || u + w > 1.0f)
        return 0;
    return inv * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) > 0.05f;
}

static int ray_hits(const hs_vertex *v, int count, const float p[3], const float d[3])
{
    for (int i = 0; i + 2 < count; i += 3)
        if (tri_blocks(v + i, p, d))
            return 1;
    return 0;
}

/* The same through the grid: the cells the ray's footprint crosses, from p
 * until it leaves the grid or rises above everything. */
static int grid_hits(const mesh_entry *m, const float p[3], const float d[3])
{
    const ray_grid *g = &m->grid;
    float fx = p[0] - g->x0, fz = p[2] - g->z0;
    int cx = (int)floorf(fx), cz = (int)floorf(fz);
    int sx = d[0] > 0 ? 1 : -1, sz = d[2] > 0 ? 1 : -1;
    float ax = fabsf(d[0]), az = fabsf(d[2]);
    /* ray length to the next cell line along x and z, and per cell */
    float tx = ax > 1e-9f ? ((sx > 0 ? (float)(cx + 1) - fx : fx - (float)cx) / ax) : INFINITY;
    float tz = az > 1e-9f ? ((sz > 0 ? (float)(cz + 1) - fz : fz - (float)cz) / az) : INFINITY;
    float dx = ax > 1e-9f ? 1.0f / ax : INFINITY, dz = az > 1e-9f ? 1.0f / az : INFINITY, t = 0;
    for (;;) {
        if (cx >= 0 && cz >= 0 && cx < g->w && cz < g->d) {
            int cell = cz * g->w + cx;
            for (int i = g->start[cell]; i < g->start[cell + 1]; i++)
                if (tri_blocks(grid_tri(m, g->idx[i]), p, d))
                    return 1;
        } else if ((cx < 0 && sx < 0) || (cz < 0 && sz < 0) || (cx >= g->w && sx > 0) || (cz >= g->d && sz > 0)) {
            return 0; /* outside and leaving */
        }
        if (p[1] + d[1] * t > g->ytop + 0.1f)
            return 0; /* above everything */
        if (tx < tz)
            t = tx, tx += dx, cx += sx;
        else
            t = tz, tz += dz, cz += sz;
        if (!isfinite(t) || t > 1e4f)
            return 0;
    }
}

const hs_vertex *hidden_sides_map_mesh(int *count, uint32_t *sum)
{
    const mesh_entry *m = current;
    if (!m || !m->mesh)
        return NULL;
    *count = m->count;
    *sum = m->sum;
    return m->mesh;
}

const hs_vertex *hidden_sides_turned_faces(int *count)
{
    const mesh_entry *m = current;
    if (!m || !m->mesh || !hs_switch.on || m->state != READY)
        return NULL;
    *count = m->over_budget ? m->faces.count0 : m->faces.count;
    return m->over_budget ? m->faces.v0 : m->faces.v;
}

int hidden_sides_ray_blocked(const float p[3], const float d[3])
{
    const mesh_entry *m = current;
    if (!m || !m->mesh)
        return -1;
    int ready = hs_switch.on && m->state == READY;
    if (ready && m->grid.start)
        return grid_hits(m, p, d);
    if (ray_hits(m->mesh, m->count, p, d))
        return 1;
    if (ready && m->over_budget)
        return ray_hits(m->faces.v0, m->faces.count0, p, d);
    return ready && ray_hits(m->faces.v, m->faces.count, p, d);
}

/* Ticket 37: where the line through p along d first meets a face of the map's
 * own mesh turned back toward -d (one a viewer looking along d sees), as the
 * signed distance from p, taking the hit nearest p on either side. The game's
 * mesh whole, at every yaw: the pivot is a point on its tops, and must not move
 * when a turn starts (ticket 34 leaves out triangles under the fringe only). */
int hidden_sides_ray_nearest(const float p[3], const float d[3], float *t_out)
{
    const mesh_entry *m = current;
    if (!m || !m->mesh)
        return 0;
    const hs_vertex *v = m->mesh;
    int found = 0;
    float best = 0.0f;
    for (int i = 0; i + 2 < m->count; i += 3) {
        const float *n = v[i].nrm;
        if (n[0] * d[0] + n[1] * d[1] + n[2] * d[2] >= 0.0f)
            continue;
        const float *a = v[i].pos, *b = v[i + 1].pos, *c = v[i + 2].pos;
        float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        float h[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
        float det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
        if (det > -1e-8f && det < 1e-8f)
            continue;
        float inv = 1.0f / det, s[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
        float u = inv * (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]);
        if (u < 0.0f || u > 1.0f)
            continue;
        float q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
        float w = inv * (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]);
        if (w < 0.0f || u + w > 1.0f)
            continue;
        float t = inv * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]);
        if (!found || fabsf(t) < fabsf(best))
            best = t, found = 1;
    }
    if (found)
        *t_out = best;
    return found;
}

void hidden_sides_install(uint8_t *exe_base, code_range text)
{
    uint8_t *hit;
    int n = scan(text, GROUP_DRAW_PATTERN, &hit);
    if (n != 1) {
        log_line("hidden sides: group draw pattern: %d matches; Hidden Sides off", n);
        return;
    }
    uint8_t *call = hit + DRAW_CALL;
    set_vptr = (set_vptr_fn)hook_rel32_target(hit + SET_VPTR_CALL);
    draw = (draw_fn)hook_rel32_target(call);

    uint8_t *tramp = hook_alloc_near(call);
    if (!tramp) {
        log_line("hidden sides: no memory near the exe for the jump; Hidden Sides off");
        return;
    }
    hook_write_jmp_abs(tramp, (const void *)hs_draw_stub);

    int64_t rel = (int64_t)(tramp - (call + 5));
    if (rel != (int32_t)rel) {
        log_line("hidden sides: jump out of reach; Hidden Sides off");
        return;
    }
    int32_t rel32 = (int32_t)rel;
    if (!hook_patch(call + 1, &rel32, 4)) {
        log_line("hidden sides: could not unprotect the draw call (error %lu); Hidden Sides off", GetLastError());
        return;
    }
    log_line("hidden sides: group draw at RVA %#llx (analysis copy: 0x37d6aa) hooked; set vertex pointer "
             "RVA %#llx (0x1a05d0), draw RVA %#llx (0x1a0ce0); switch at %p",
             (unsigned long long)(hit - exe_base), (unsigned long long)((uint8_t *)set_vptr - exe_base),
             (unsigned long long)((uint8_t *)draw - exe_base), (void *)&hs_switch.on);

    uint8_t *dev_lea;
    if ((n = scan(text, RING_DEVICE_PATTERN, &dev_lea)) == 1) {
        uint8_t *dev = hook_rip_target(dev_lea, 3, 7);
        ring = (const volatile uint32_t *)(dev + RING_OFFSET);
        log_line("hidden sides: vertex ring at %p (RVA %#llx, analysis copy: 0xfd0280): %u bytes", (void *)ring,
                 (unsigned long long)((const uint8_t *)ring - exe_base), (unsigned)ring[0]);
    } else {
        log_line("hidden sides: vertex ring pattern: %d matches; draws not split to fit it", n);
    }
}
