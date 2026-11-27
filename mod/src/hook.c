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
