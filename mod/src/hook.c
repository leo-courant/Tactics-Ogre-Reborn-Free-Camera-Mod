#include <string.h>
#include <windows.h>

#include "hook.h"

uint8_t *hook_alloc_near(uint8_t *target)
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

void hook_write_jmp_abs(uint8_t *at, const void *dest)
{
    static const uint8_t jmp_abs[6] = {0xFF, 0x25, 0, 0, 0, 0}; /* jmp [rip+0] */
    memcpy(at, jmp_abs, 6);
    memcpy(at + 6, &dest, 8);
    FlushInstructionCache(GetCurrentProcess(), at, 14);
}

uint8_t *hook_rel32_target(uint8_t *insn)
{
    int32_t rel;
    memcpy(&rel, insn + 1, 4);
    return insn + 5 + rel;
}

uint8_t *hook_rip_target(uint8_t *insn, int disp_at, int len)
{
    int32_t disp;
    memcpy(&disp, insn + disp_at, 4);
    return insn + len + disp;
}

int hook_patch(uint8_t *at, const void *bytes, int n)
{
    DWORD old;
    if (!VirtualProtect(at, (SIZE_T)n, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memcpy(at, bytes, (size_t)n);
    VirtualProtect(at, (SIZE_T)n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, (SIZE_T)n);
    return 1;
}

void *hook_entry(uint8_t *entry, int stolen, const void *hook, const char **why)
{
    uint8_t *page = hook_alloc_near(entry);
    if (!page) {
        *why = "no memory near the exe";
        return NULL;
    }
    int64_t rel = (int64_t)(page - (entry + 5));
    if (rel != (int32_t)rel || stolen < 5 || stolen > 16) {
        *why = "jump out of reach";
        return NULL;
    }
    hook_write_jmp_abs(page, hook);
    uint8_t *gateway = page + 16;
    memcpy(gateway, entry, (size_t)stolen);
    hook_write_jmp_abs(gateway + stolen, entry + stolen);
    uint8_t patch[16];
    memset(patch, 0x90, sizeof patch); /* nop out the rest of the stolen bytes */
    patch[0] = 0xE9;
    int32_t rel32 = (int32_t)rel;
    memcpy(patch + 1, &rel32, 4);
    if (!hook_patch(entry, patch, stolen)) {
        *why = "could not unprotect the code";
        return NULL;
    }
    return gateway;
}
