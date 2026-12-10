/* Tactics Ogre Reborn Free Camera: entry point.
 *
 * Waiting for the DRM wrapper (ADR 0001)
 * --------------------------------------
 * The game's code ships AES-encrypted inside Steam's SteamStub wrapper. Windows
 * loads this DLL as one of the exe's imports, so DllMain runs before the exe's
 * entry point, which is the wrapper's stub: at that moment .text is still
 * ciphertext, and the byte patterns we search for are not there to be found.
 * Patching .text then would also be undone, because decryption overwrites it.
 *
 * So DllMain only redirects one slot of the exe's import table (in .rdata, which
 * the wrapper leaves alone): _initterm_e, from the C runtime. The stub decrypts
 * .text, then jumps to the game's original entry point, the MSVC CRT startup
 * (__scrt_common_main_seh), which always calls _initterm_e once, early, to run
 * the game's C initializers (RVA 0x550b76 in the analysis copy, through a
 * jmp [import] thunk). The first call whose return address lies in .text is
 * therefore game code running: decryption is complete, and none of the game's
 * own initializers (C or C++) or main has run yet. We do the mod's setup there,
 * restore the slot and pass the call on. Calls from outside .text (the stub, if
 * it used the slot) are passed on and counted, not acted on.
 *
 * Not GetSystemTimeAsFileTime, the import __security_init_cookie calls even
 * earlier: the loader (Wine's as well as Windows') randomizes the security
 * cookie through the exe's load config, and then that call is skipped.
 */

#include <string.h>
#include <windows.h>

#include "camera_mode.h"
#include "cursor.h"
#include "fade.h"
#include "facing.h"
#include "glow.h"
#include "ground.h"
#include "hook.h"
#include "hidden_sides_hook.h"
#include "kbm.h"
#include "keep_view.h"
#include "log.h"
#include "map_objects.h"
#include "notice.h"
#include "parts.h"
#include "placement.h"
#include "scan.h"
#include "settings.h"
#include "yaw.h"

#ifndef MOD_VERSION
#define MOD_VERSION "dev" /* mod/build.sh passes mod/VERSION */
#endif

/* The game's XInput pad poll: reads pads 0-3 with XInputGetState into a table.
 * RVA 0x10a420 in the analysis copy. Wildcards cover the RIP-relative operands
 * (security cookie, pad table, XInputGetState import slot), which move whenever
 * the game is rebuilt. Unique in .text. */
static const char PAD_POLL_PATTERN[] =
    "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 40 48 8B 05 ?? ?? ?? ?? 48 33 C4 "
    "48 89 44 24 30 48 8B F1 C7 41 30 00 00 00 00 33 FF 48 8D 1D ?? ?? ?? ?? "
    "8B 0B 48 8D 54 24 20 33 C0 48 89 44 24 20 48 89 44 24 28 FF 15 ?? ?? ?? ?? 85 C0";
#define PAD_POLL_LEA_OFFSET 0x2A /* lea rbx, [rip+disp32]: the pad table */

static uint8_t *exe_base;
static code_range exe_text;

/* The import whose first call from .text tells us the game code is running. */
#define WAIT_DLL "api-ms-win-crt-runtime-l1-1-0.dll"
#define WAIT_FUNC "_initterm_e"
typedef int (__cdecl *initterm_e_fn)(void *first, void *last);
static initterm_e_fn real_initterm_e;
static void **wait_slot;
static volatile LONG game_started;
static volatile LONG calls_before;

static int in_text(const void *p)
{
    return (const uint8_t *)p >= exe_text.start && (const uint8_t *)p < exe_text.start + exe_text.size;
}

static int write_slot(void **slot, void *value)
{
    DWORD old;
    if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old))
        return 0;
    *slot = value;
    VirtualProtect(slot, sizeof *slot, old, &old);
    return 1;
}

static uint8_t *find_pad_poll(const char *when)
{
    uint8_t *hit;
    int n = scan(exe_text, PAD_POLL_PATTERN, &hit);
    if (n != 1) {
        log_line("%s: pad poll pattern: %d matches", when, n);
        return NULL;
    }
    int32_t disp;
    memcpy(&disp, hit + PAD_POLL_LEA_OFFSET + 3, sizeof disp);
    uint8_t *table = hit + PAD_POLL_LEA_OFFSET + 7 + disp;
    log_line("%s: pad poll found at %p (RVA %#llx, analysis copy: 0x10a420), 1 match; "
             "pad table at RVA %#llx (analysis copy: 0xfc5910)",
             when, (void *)hit, (unsigned long long)(hit - exe_base),
             (unsigned long long)(table - exe_base));
    return hit;
}

/* Runs once, on the game's main thread, at the first instruction-level moment
 * the decrypted game code runs. Later tickets install their hooks here.
 *
 * Turning is all or nothing (ADR 0009, parts.c): the parts a turned view needs
 * start first, each saying in the log whether it did. If one didn't, Camera
 * Mode stays off for the session (camera_mode.c passes the pad through), the
 * Yaw Offset stays 0, so the needed parts that did start change nothing, and
 * the extras are left out: the game plays as stock. Otherwise the extras
 * start, each on its own. */
static void on_game_code_running(void *caller)
{
    log_line("game code running: first " WAIT_FUNC " call from .text, return RVA %#llx "
             "(analysis copy: 0x550b7b), after %ld calls from outside .text",
             (unsigned long long)((uint8_t *)caller - exe_base), calls_before);
    uint8_t *pad_poll = find_pad_poll("after decryption");
    settings_load();
    part_started(PART_HIDDEN_SIDES, hidden_sides_install(exe_base, exe_text));
    part_started(PART_FACING, facing_install(exe_base, exe_text));
    part_started(PART_PLACEMENT, placement_install(exe_base, exe_text));
    part_started(PART_YAW, yaw_install(exe_base, exe_text));
    part_started(PART_KEEP_VIEW, keep_view_install(exe_base, exe_text));
    part_started(PART_CURSOR, cursor_install(exe_base, exe_text));
    part_started(PART_KBM, kbm_install(exe_base));
    if (pad_poll)
        part_started(PART_CAMERA_MODE, camera_mode_install(exe_base, exe_text, pad_poll));
    else {
        log_line("camera mode: no pad poll; Camera Mode off");
        part_started(PART_CAMERA_MODE, 0);
    }
    parts_log_turning();
    if (parts_turning()) {
        part_started(PART_FIGURES, fade_install(exe_base, exe_text));
        part_started(PART_CURSOR_HAND, facing_hand_found());
        part_started(PART_MAP_OBJECTS, map_objects_install(exe_base, exe_text));
        part_started(PART_GROUND, ground_install(exe_base, exe_text));
        part_started(PART_GLOW, glow_install(exe_base, exe_text));
    }
    parts_log_summary();
    notice_install(exe_base, exe_text); /* last: it shows how many parts are off */
}

static int __cdecl hook_initterm_e(void *first, void *last)
{
    void *caller = __builtin_return_address(0);
    if (in_text(caller)) {
        if (InterlockedExchange(&game_started, 1) == 0) {
            write_slot(wait_slot, (void *)real_initterm_e);
            on_game_code_running(caller);
        }
    } else {
        InterlockedIncrement(&calls_before);
    }
    return real_initterm_e(first, last);
}

static void attach(HMODULE self)
{
    log_open(self);
    exe_base = (uint8_t *)GetModuleHandleW(NULL);
    exe_text = code_section(exe_base);

    wchar_t exe_w[MAX_PATH];
    char exe[MAX_PATH * 3];
    if (!GetModuleFileNameW(NULL, exe_w, MAX_PATH) ||
        !WideCharToMultiByte(CP_UTF8, 0, exe_w, -1, exe, sizeof exe, NULL, NULL))
        lstrcpyA(exe, "?");
    log_line("tor-free-camera %s loaded as dinput8.dll into %s", MOD_VERSION, exe);
    log_line("exe base %p, .text RVA %#llx size %#llx", (void *)exe_base,
             (unsigned long long)(exe_text.start - exe_base), (unsigned long long)exe_text.size);
    if (!exe_text.start) {
        log_line("no .text section; doing nothing");
        return;
    }

    /* Reading .text is harmless here; this shows the code is still encrypted. */
    find_pad_poll("in DllMain");

    wait_slot = hook_import_slot(exe_base, WAIT_DLL, WAIT_FUNC);
    if (!wait_slot) {
        log_line(WAIT_FUNC " import not found; doing nothing");
        return;
    }
    real_initterm_e = (initterm_e_fn)*wait_slot;
    if (!write_slot(wait_slot, (void *)hook_initterm_e)) {
        log_line("could not write the import slot (error %lu); doing nothing", GetLastError());
        return;
    }
    log_line("waiting for decryption: redirected the exe's " WAIT_FUNC " import (slot RVA %#llx)",
             (unsigned long long)((uint8_t *)wait_slot - exe_base));
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        attach(inst);
    }
    return TRUE;
}
