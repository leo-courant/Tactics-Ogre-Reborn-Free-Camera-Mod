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

#include <string.h>
#include <windows.h>

#include "hidden_sides.h"
#include "hidden_sides_hook.h"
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

/* Analysis switch: memscan finds the marker and flips `on` to compare with and
 * without Hidden Sides in one session. Not a player setting. */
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
    int built;
    hs_faces faces;
} mesh_entry;

#define MAX_MESHES 8
#define KEEP_MS 10000
static mesh_entry meshes[MAX_MESHES];
static mesh_entry *current;

static uint32_t mesh_sum(const hs_vertex *v, int count)
{
    uint32_t h = 2166136261u;
    int step = count / 64 + 1;
    for (int i = 0; i < count; i += step) {
        const uint8_t *p = (const uint8_t *)v[i].pos;
        for (int k = 0; k < 12; k++)
            h = (h ^ p[k]) * 16777619u;
    }
    return h;
}

static mesh_entry *find_or_build(const hs_vertex *mesh, int count)
{
    uint32_t sum = mesh_sum(mesh, count);
    ULONGLONG now = GetTickCount64();
    for (int i = 0; i < MAX_MESHES; i++)
        if (meshes[i].mesh == mesh && meshes[i].count == count && meshes[i].sum == sum) {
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
    slot->mesh = mesh, slot->count = count, slot->sum = sum, slot->last_used = now;

    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    int rc = hs_build(mesh, count, &slot->faces);
    QueryPerformanceCounter(&t1);
    double ms = 1000.0 * (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
    const hs_stats *st = &slot->faces.stats;
    if (rc < 0) {
        log_line("hidden sides: mesh %p (%d vertices): build failed (out of memory)", (void *)mesh, count);
        return slot; /* built = 0: draws nothing, and isn't retried for this mesh */
    }
    slot->built = 1;
    log_line("hidden sides: mesh %p (%d vertices): %d new vertices, %d pieces (%d borrowed a "
             "neighbour's texture, %d dropped with no face behind them), %.1f ms",
             (void *)mesh, count, slot->faces.count, st->pieces, st->fallback,
             st->no_source - st->fallback, ms);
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
        current = find_or_build(mesh, (int)hdr[1]);
        if (current && current->built)
            hs_update_colours(mesh, &current->faces);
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

/* A page within rel32 reach of target, for the jump to the stub. */
static uint8_t *alloc_near(uint8_t *target)
{
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    uintptr_t gran = si.dwAllocationGranularity, base = (uintptr_t)target & ~(gran - 1);
    for (uintptr_t d = gran; d < 0x7ff00000u; d += gran) {
        for (int dir = -1; dir <= 1; dir += 2) {
            if (dir < 0 && d > base)
                continue;
            void *p = VirtualAlloc((void *)(dir < 0 ? base - d : base + d), gran, MEM_RESERVE | MEM_COMMIT,
                                   PAGE_EXECUTE_READWRITE);
            if (p)
                return p;
        }
    }
    return NULL;
}

static uint8_t *call_target(uint8_t *call)
{
    int32_t rel;
    memcpy(&rel, call + 1, 4);
    return call + 5 + rel;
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
    set_vptr = (set_vptr_fn)call_target(hit + SET_VPTR_CALL);
    draw = (draw_fn)call_target(call);

    uint8_t *tramp = alloc_near(call);
    if (!tramp) {
        log_line("hidden sides: no memory near the exe for the jump; Hidden Sides off");
        return;
    }
    static const uint8_t jmp_abs[6] = {0xFF, 0x25, 0, 0, 0, 0}; /* jmp [rip+0] */
    void *stub = (void *)hs_draw_stub;
    memcpy(tramp, jmp_abs, 6);
    memcpy(tramp + 6, &stub, 8);
    FlushInstructionCache(GetCurrentProcess(), tramp, 14);

    int64_t rel = (int64_t)(tramp - (call + 5));
    if (rel != (int32_t)rel) {
        log_line("hidden sides: jump out of reach; Hidden Sides off");
        return;
    }
    DWORD old;
    if (!VirtualProtect(call + 1, 4, PAGE_EXECUTE_READWRITE, &old)) {
        log_line("hidden sides: could not unprotect the draw call (error %lu); Hidden Sides off", GetLastError());
        return;
    }
    int32_t rel32 = (int32_t)rel;
    memcpy(call + 1, &rel32, 4);
    VirtualProtect(call + 1, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
    log_line("hidden sides: group draw at RVA %#llx (analysis copy: 0x37d6aa) hooked; set vertex pointer "
             "RVA %#llx (0x1a05d0), draw RVA %#llx (0x1a0ce0); switch at %p",
             (unsigned long long)(hit - exe_base), (unsigned long long)((uint8_t *)set_vptr - exe_base),
             (unsigned long long)((uint8_t *)draw - exe_base), (void *)&hs_switch.on);
}
