/* dinput8.dll proxy: the game imports DirectInput8Create from DINPUT8.dll, so a
 * dinput8.dll next to the exe (loaded first under WINEDLLOVERRIDES=dinput8=n,b)
 * is how the mod gets into the process. Every export (named in dinput8.def)
 * forwards to the system's real dinput8.dll, loaded on first use: LoadLibrary
 * is not safe in DllMain. */

#include <windows.h>

#include "log.h"

static HMODULE real_dinput8(void)
{
    static HMODULE real;
    if (!real) {
        wchar_t path[MAX_PATH];
        UINT n = GetSystemDirectoryW(path, MAX_PATH);
        if (n == 0 || n + 13 >= MAX_PATH) {
            log_line("proxy: GetSystemDirectoryW failed");
            return NULL;
        }
        lstrcatW(path, L"\\dinput8.dll");
        real = LoadLibraryW(path);
        log_line("proxy: real dinput8.dll %s (handle %p)", real ? "loaded" : "NOT loaded", (void *)real);
    }
    return real;
}

static FARPROC real_proc(const char *name)
{
    HMODULE real = real_dinput8();
    FARPROC p = real ? GetProcAddress(real, name) : NULL;
    if (!p)
        log_line("proxy: %s missing from the real dinput8.dll", name);
    return p;
}

typedef HRESULT (WINAPI *create_fn)(HINSTANCE, DWORD, REFIID, LPVOID *, LPUNKNOWN);
typedef HRESULT (WINAPI *void_fn)(void);
typedef HRESULT (WINAPI *class_fn)(REFCLSID, REFIID, LPVOID *);

HRESULT WINAPI proxy_DirectInput8Create(HINSTANCE inst, DWORD version, REFIID riid,
                                        LPVOID *out, LPUNKNOWN outer)
{
    static create_fn real;
    if (!real && !(real = (create_fn)(void *)real_proc("DirectInput8Create")))
        return E_FAIL;
    return real(inst, version, riid, out, outer);
}

HRESULT WINAPI proxy_DllCanUnloadNow(void)
{
    void_fn real = (void_fn)(void *)real_proc("DllCanUnloadNow");
    return real ? real() : S_FALSE;
}

HRESULT WINAPI proxy_DllGetClassObject(REFCLSID clsid, REFIID riid, LPVOID *out)
{
    class_fn real = (class_fn)(void *)real_proc("DllGetClassObject");
    return real ? real(clsid, riid, out) : E_FAIL;
}

HRESULT WINAPI proxy_DllRegisterServer(void)
{
    void_fn real = (void_fn)(void *)real_proc("DllRegisterServer");
    return real ? real() : E_FAIL;
}

HRESULT WINAPI proxy_DllUnregisterServer(void)
{
    void_fn real = (void_fn)(void *)real_proc("DllUnregisterServer");
    return real ? real() : E_FAIL;
}
