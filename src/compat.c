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

/* Block 1.30 globals and cdecl loader, validated by build_patch.py. */
static int __cdecl upload_bitmap(LPCSTR name, int width, int height)
{
    HMODULE game = GetModuleHandleW(NULL);
    HRSRC resource = FindResourceA(game, name, RT_BITMAP);
    if (!resource) return 0;
    DWORD resource_size = SizeofResource(game, resource);
    const BITMAPINFOHEADER *header = (const BITMAPINFOHEADER *)
        LockResource(LoadResource(game, resource));
    if (!header || resource_size < sizeof(*header) ||
        header->biSize != sizeof(*header) || header->biBitCount != 8 ||
        header->biCompression != BI_RGB || header->biWidth != width ||
        header->biHeight != height || width != 640 || height != 272)
        return 0;
    DWORD count = header->biClrUsed ? header->biClrUsed : 256;
    if (count > 256) return 0;
    DWORD stride = ((DWORD)width + 3) & ~3u;
    DWORD offset = header->biSize + count * sizeof(RGBQUAD);
    if (offset > resource_size || stride * (DWORD)height > resource_size - offset)
        return 0;
    const RGBQUAD *colors = (const RGBQUAD *)(header + 1);
    PALETTEENTRY entries[256] = {0};
    for (DWORD i = 0; i < count; ++i) {
        entries[i].peRed = colors[i].rgbRed;
        entries[i].peGreen = colors[i].rgbGreen;
        entries[i].peBlue = colors[i].rgbBlue;
    }
    LPDIRECTDRAWPALETTE palette = *(LPDIRECTDRAWPALETTE *)0x004baf40;
    LPDIRECTDRAWSURFACE surface = *(LPDIRECTDRAWSURFACE *)0x004baf3c;
    if (!palette || !surface) return 0;
    HRESULT result = IDirectDrawPalette_SetEntries(palette, 0, 0, count, entries);
    if (FAILED(result)) return 0;
    PALETTEENTRY actual[256];
    result = IDirectDrawPalette_GetEntries(palette, 0, 0, count, actual);
    if (FAILED(result)) return 0;
    BYTE translation[256];
    for (DWORD i = 0; i < 256; ++i) translation[i] = (BYTE)i;
    for (DWORD i = 0; i < count; ++i) {
        /* Preserve the source color key and colors unaffected by reserved entries. */
        if (i == 71 || (entries[i].peRed == actual[i].peRed &&
                        entries[i].peGreen == actual[i].peGreen &&
                        entries[i].peBlue == actual[i].peBlue))
            continue;
        DWORD best_distance = MAXDWORD;
        for (DWORD j = 0; j < count; ++j) {
            if (j == 71) continue;
            int red = (int)entries[i].peRed - actual[j].peRed;
            int green = (int)entries[i].peGreen - actual[j].peGreen;
            int blue = (int)entries[i].peBlue - actual[j].peBlue;
            DWORD distance = (DWORD)(red * red + green * green + blue * blue);
            if (distance < best_distance) {
                best_distance = distance;
                translation[i] = (BYTE)j;
            }
        }
    }
    DDSURFACEDESC description = {0};
    description.dwSize = sizeof(description);
    result = IDirectDrawSurface_Lock(surface, NULL, &description,
                                    DDLOCK_WAIT | DDLOCK_WRITEONLY, NULL);
    if (FAILED(result)) return 0;
    if (!description.lpSurface || description.lPitch < width ||
        description.dwWidth < (DWORD)width || description.dwHeight < (DWORD)height) {
        IDirectDrawSurface_Unlock(surface, NULL);
        return 0;
    }
    const BYTE *pixels = (const BYTE *)header + offset;
    for (int row = 0; row < height; ++row) {
        BYTE *destination = (BYTE *)description.lpSurface + row * description.lPitch;
        const BYTE *source = pixels + (height - 1 - row) * stride;
        for (int column = 0; column < width; ++column)
            destination[column] = translation[source[column]];
    }
    result = IDirectDrawSurface_Unlock(surface, NULL);
    if (FAILED(result)) return 0;
    DDCOLORKEY key = {71, 71};
    return SUCCEEDED(IDirectDrawSurface_SetColorKey(surface, DDCKEY_SRCBLT, &key));
}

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

        BYTE *loader = (BYTE *)0x00402420;
        static const BYTE expected[5] = {0x8b, 0x44, 0x24, 0x04, 0x83};
        if (memcmp(loader, expected, sizeof(expected)) != 0) return E_FAIL;
        DWORD protection;
        if (!VirtualProtect(loader, 5, PAGE_EXECUTE_READWRITE, &protection)) return E_FAIL;
        int32_t distance = (int32_t)((uintptr_t)upload_bitmap - (uintptr_t)(loader + 5));
        loader[0] = 0xe9;
        memcpy(loader + 1, &distance, sizeof(distance));
        DWORD unused;
        VirtualProtect(loader, 5, protection, &unused);
        FlushInstructionCache(GetCurrentProcess(), loader, 5);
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
