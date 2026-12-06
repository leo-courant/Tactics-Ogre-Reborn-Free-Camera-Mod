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
 * At the call, the game holds the mesh descriptor in r14 and the group's first
 * vertex in r13d (both callee-saved). A small assembly stub stores them before
 * jumping to the C hook. The call's rel32 can only reach +-2 GB, so it points
 * at a jump placed next to the exe, which goes on to the stub in this DLL.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "hidden_sides.h"
#include "hidden_sides_hook.h"
#include "hook.h"
#include "log.h"
#include "scan.h"

/* The map mesh's group draw on the CPU path: load the vertex block, set the
 * vertex pointer (call at +0x1c), draw a triangle list of the group's count
 * (call at +0x2c). RVA 0x37d6aa in the analysis copy. Unique in .text. */
static const char GROUP_DRAW_PATTERN[] =
    "4D 63 46 08 4D 03 C6 41 8B 40 08 41 0F AF C5 41 8B 50 0C 49 03 C0 48 03 D0 "
    "48 8B CF E8 ?? ?? ?? ?? 44 8B 03 BA 03 00 00 00 48 8B CF E8 ?? ?? ?? ??";
#define SET_VPTR_CALL 0x1c
#define DRAW_CALL 0x2c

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

/* Built Hidden Sides, per mesh. Kept a while after their map is gone, because
 * the renderer may still be playing a command list that points into them. */
typedef struct {
    const hs_vertex *mesh;
    int count;
    uint32_t sum;
    ULONGLONG last_used;
    int flags; /* hs_build flags it was built with, and EDITS_ON if the user's edits were applied */
    int built;
    hs_faces faces;
} mesh_entry;

#define MAX_MESHES 8
#define KEEP_MS 10000
static mesh_entry meshes[MAX_MESHES];
static mesh_entry *current;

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
 * without the mod. */
#define EDITS_ON 0x100
#define EDITS_DIR L"tor-free-camera-edits"

static char *read_text(const wchar_t *path)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    LARGE_INTEGER size;
    char *text = NULL;
    DWORD got;
    if (GetFileSizeEx(h, &size) && size.QuadPart < (16 << 20) && (text = malloc((size_t)size.QuadPart + 1)) &&
        ReadFile(h, text, (DWORD)size.QuadPart, &got, NULL) && got == (DWORD)size.QuadPart)
        text[got] = 0;
    else
        free(text), text = NULL;
    CloseHandle(h);
    return text;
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

static mesh_entry *find_or_build(const hs_vertex *mesh, int count, int flags)
{
    uint32_t sum = hs_mesh_sum(mesh, count);
    ULONGLONG now = GetTickCount64();
    for (int i = 0; i < MAX_MESHES; i++)
        if (meshes[i].mesh == mesh && meshes[i].count == count && meshes[i].sum == sum && meshes[i].flags == flags) {
            meshes[i].last_used = now;
            return &meshes[i];
        }
    mesh_entry *slot = NULL;
    for (int i = 0; i < MAX_MESHES && !slot; i++)
        if (!meshes[i].mesh || now - meshes[i].last_used > KEEP_MS)
            slot = &meshes[i];
    if (!slot)
        return NULL; /* everything in use; try again next frame */
    if (slot->built)
        hs_free(&slot->faces);
    memset(slot, 0, sizeof *slot);
    slot->mesh = mesh, slot->count = count, slot->sum = sum, slot->last_used = now, slot->flags = flags;

    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    int nedits = 0, story = 0;
    wchar_t file[104];
    hs_edit *edits = find_edits(count, sum, &nedits, &story, file, 104);
    if (story) {
        dump_mesh(mesh, count, sum);
        log_line("hidden sides: mesh %p (%d vertices, key %d %08x): a story room (%ls): drawn as the game draws it, "
                 "no Hidden Sides built, no painted tiles applied",
                 (void *)mesh, count, count, sum, file);
        return slot; /* built = 0: draws nothing, and isn't looked up again for this mesh */
    }
    if (!(flags & EDITS_ON))
        free(edits), edits = NULL, nedits = 0;
    int rc = hs_build_edited(mesh, count, flags & ~EDITS_ON, edits, nedits, &slot->faces);
    free(edits);
    QueryPerformanceCounter(&t1);
    double ms = 1000.0 * (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
    const hs_stats *st = &slot->faces.stats;
    if (rc < 0) {
        log_line("hidden sides: mesh %p (%d vertices): build failed (out of memory)", (void *)mesh, count);
        return slot; /* built = 0: draws nothing, and isn't retried for this mesh */
    }
    slot->built = 1;
    dump_mesh(mesh, count, sum);
    log_line("hidden sides: mesh %p (%d vertices, key %d %08x, flags %d): %d new vertices, %d pieces (%d borrowed a "
             "neighbour's texture, %d dropped with no face behind them, %d of %d far-side tiles replaced: "
             "%d painted for other edges, %d a castle front's one-off tiles), %.1f ms",
             (void *)mesh, count, count, sum, flags, slot->faces.count, st->pieces, st->fallback, st->no_source - st->fallback,
             st->resourced, st->misfit + st->feature, st->misfit, st->feature, ms);
    if (nedits)
        log_line("hidden sides: %ls: %d painted tiles applied, %d found no new face", file, slot->faces.edited,
                 slot->faces.missed);
    return slot;
}

void hs_draw_hook(void *cmd, int topology, int count)
{
    draw(cmd, topology, count);
    if (!hs_switch.on)
        return;

    /* The vertex block, exactly as the game reads it at the pattern. */
    const uint8_t *desc = hs_reg_desc;
    const uint8_t *block = desc + *(const int32_t *)(desc + 8);
    const uint32_t *hdr = (const uint32_t *)block;
    if (hdr[2] != sizeof(hs_vertex) || hdr[1] % 3 || hdr[1] == 0 || hdr[1] > 3000000)
        return;
    const hs_vertex *mesh = (const hs_vertex *)(block + hdr[3]);
    int first = hs_reg_first;

    if (first == 0) { /* the mesh's first group: once a frame */
        uint32_t mode = hs_switch.on;
        int flags = mode & HS_T13_TEXTURES ? 0 : HS_MATCH_EDGES | (mode & HS_T16_STRUCTURES ? 0 : HS_PLAIN_CASTLE);
        if (flags == (HS_MATCH_EDGES | HS_PLAIN_CASTLE) && !(mode & HS_NO_EDITS))
            flags |= EDITS_ON; /* the user's edits are painted on today's generator only */
        current = find_or_build(mesh, (int)hdr[1], flags);
        if (current && current->built)
            hs_update_colours(mesh, &current->faces, !(mode & HS_FAR_LIGHT));
    }
    if (!current || !current->built || current->mesh != mesh)
        return;
    int start, n;
    hs_group_range(&current->faces, first, count, &start, &n);
    if (n <= 0)
        return;
    set_vptr(cmd, &current->faces.v[start]);
    draw(cmd, topology, n);
}

/* Möller-Trumbore, counting only faces turned toward d (the ones the game
 * draws for a viewer there) and hits beyond a small start offset. */
static int ray_hits(const hs_vertex *v, int count, const float p[3], const float d[3])
{
    for (int i = 0; i + 2 < count; i += 3) {
        const float *n = v[i].nrm;
        if (n[0] * d[0] + n[1] * d[1] + n[2] * d[2] <= 0.0f)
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
        if (inv * (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) > 0.05f)
            return 1;
    }
    return 0;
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

int hidden_sides_ray_blocked(const float p[3], const float d[3])
{
    const mesh_entry *m = current;
    if (!m || !m->mesh)
        return -1;
    if (ray_hits(m->mesh, m->count, p, d))
        return 1;
    return hs_switch.on && m->built && ray_hits(m->faces.v, m->faces.count, p, d);
}

/* Ticket 37: where the line through p along d first meets a face of the map's
 * own mesh turned back toward -d (one a viewer looking along d sees), as the
 * signed distance from p, taking the hit nearest p on either side. */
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
}
