#include <string.h>
#include <windows.h>

#include "hook.h"

/* The exe's import table slot for dll!func, or NULL. */
void **hook_import_slot(uint8_t *base, const char *dll, const char *func)
{
#ifdef TORFC_BREAK
    if (strstr(func, TORFC_BREAK)) /* test builds only, as scan() (ticket 84) */
        return NULL;
#endif
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress)
        return NULL;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir.VirtualAddress); d->Name; d++) {
        if (lstrcmpiA((const char *)(base + d->Name), dll) != 0 || !d->OriginalFirstThunk)
            continue;
        IMAGE_THUNK_DATA *names = (IMAGE_THUNK_DATA *)(base + d->OriginalFirstThunk);
        void **slots = (void **)(base + d->FirstThunk);
        for (size_t i = 0; names[i].u1.AddressOfData; i++) {
            if (IMAGE_SNAP_BY_ORDINAL(names[i].u1.Ordinal))
                continue;
            IMAGE_IMPORT_BY_NAME *ibn = (IMAGE_IMPORT_BY_NAME *)(base + names[i].u1.AddressOfData);
            if (lstrcmpA((const char *)ibn->Name, func) == 0)
                return &slots[i];
        }
    }
    return NULL;
}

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

int hook_write_slot(void **slot, void *value, void **old)
{
    DWORD prot;
    if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &prot))
        return 0;
    if (old)
        *old = *slot;
    *slot = value;
    VirtualProtect(slot, sizeof *slot, prot, &prot);
    return 1;
}
