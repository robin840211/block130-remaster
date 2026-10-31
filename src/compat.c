#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <ddraw.h>
#include <stdint.h>
#include <string.h>

static HMODULE module;
static HMODULE renderer;
typedef HRESULT (WINAPI *DrawCreate)(GUID *, LPDIRECTDRAW *, IUnknown *);
static DrawCreate renderer_create;

HRESULT WINAPI DirectDrawCreate(GUID *guid, LPDIRECTDRAW *draw, IUnknown *outer)
{
    if (!renderer_create) {
        WCHAR path[MAX_PATH];
        DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
        if (!length || length >= MAX_PATH) return E_FAIL;
        WCHAR *slash = wcsrchr(path, L'\\');
        if (!slash || (slash - path) + 11 >= MAX_PATH) return E_FAIL;
        wcscpy_s(slash + 1, MAX_PATH - (size_t)(slash + 1 - path), L"B130R.dll");
        renderer = LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
                                             LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!renderer) return HRESULT_FROM_WIN32(GetLastError());
        DrawCreate create = (DrawCreate)GetProcAddress(renderer, "DirectDrawCreate");
        if (!create) return E_NOINTERFACE;
        renderer_create = create;
    }
    return renderer_create(guid, draw, outer);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        module = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
