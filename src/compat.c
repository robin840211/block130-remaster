#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <ddraw.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "editor.h"

static HMODULE module;
static HMODULE renderer;
typedef HRESULT (WINAPI *DrawCreate)(GUID *, LPDIRECTDRAW *, IUnknown *);
static DrawCreate renderer_create;

#define GAME_INT(address) (*(int *)(address))
typedef int (WINAPI *SoundLoad)(unsigned int, LPCSTR);
typedef void (WINAPI *SoundFree)(unsigned int);
typedef int (WINAPI *SoundControl)(unsigned int, int);
typedef int (WINAPI *SoundStop)(unsigned int);
typedef void (__cdecl *DialogDraw)(int);
typedef int (__cdecl *DialogAnimate)(int);
typedef void (__cdecl *TextDraw)(int, int, const char *, int);
typedef int (__cdecl *TextWidth)(const char *);

static const char *const pack_names[] = {"original", "arcade"};
static const char *const sound_names[] = {
    "block.wav", "title.wav", "ball.wav", "pad.wav", "gameover.wav",
    "bgm.wav", "clear.wav", "block2.wav", "big.wav", "small.wav",
    "error.wav", "item.wav", "open.wav", "close.wav", "change.wav",
    "ending.wav", "ranking.wav", "nameentry.wav", "mugen.wav", "reverse.wav"
};
static const int sound_volumes[] = {
    -500, 0, -1200, -1200, 0, 0, 0, -200, -500, -500,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
static const uintptr_t sound_calls[] = {
    0x40111c, 0x401133, 0x401147, 0x40115f, 0x401177,
    0x40118b, 0x40119f, 0x4011b3, 0x4011cb, 0x4011e3,
    0x4011fb, 0x40120f, 0x401223, 0x401237, 0x40124b,
    0x40125f, 0x401273, 0x401287, 0x40129b, 0x4012af
};
static char game_directory[MAX_PATH];
static char settings_path[MAX_PATH];
static int selected_pack;
static int previous_down;

static BOOL initialize_sound_pack(void)
{
    DWORD length = GetModuleFileNameA(NULL, game_directory, MAX_PATH);
    if (!length || length >= MAX_PATH) return FALSE;
    char *slash = strrchr(game_directory, '\\');
    if (!slash) return FALSE;
    slash[1] = '\0';
    if (strlen(game_directory) + 48 >= MAX_PATH) return FALSE;
    sprintf_s(settings_path, MAX_PATH, "%sblock130-modern.ini", game_directory);
    char selection[32];
    GetPrivateProfileStringA("Audio", "SoundPack", "original", selection,
                             sizeof(selection), settings_path);
    selected_pack = _stricmp(selection, "arcade") == 0;
    return TRUE;
}

static int WINAPI load_pack_sound(unsigned int slot, LPCSTR original_path)
{
    (void)original_path;
    if (slot >= 20) return 0;
    char path[MAX_PATH];
    sprintf_s(path, MAX_PATH, "%swave\\%s\\%s", game_directory,
              pack_names[selected_pack], sound_names[slot]);
    return ((SoundLoad)0x0040db50)(slot, path);
}

static void play_sound(unsigned int slot)
{
    ((SoundStop)0x0040df10)(slot);
    ((SoundControl)0x0040de80)(slot, 0);
}

static void switch_sound_pack(void)
{
    for (unsigned int slot = 0; slot < 20; ++slot)
        ((SoundFree)0x0040ddd0)(slot);
    selected_pack = 1 - selected_pack;
    for (unsigned int slot = 0; slot < 20; ++slot) {
        load_pack_sound(slot, NULL);
        ((SoundControl)0x0040e3b0)(slot, sound_volumes[slot]);
    }
    play_sound(1);
    WritePrivateProfileStringA("Audio", "SoundPack", pack_names[selected_pack], settings_path);
}

static void draw_option_text(int row, const char *text, int style)
{
    int center = GAME_INT(0x004b8d28) * 8 + GAME_INT(0x004b8d30) * 4;
    int width = ((TextWidth)0x004028e0)(text);
    ((TextDraw)0x004026c0)(center - width / 2,
                          (GAME_INT(0x004b8d2c) + row) * 16, text, style);
}

static void __cdecl draw_options(void)
{
    static const int rows[] = {4, 6, 8, 10, 12, 16};
    GAME_INT(0x004b8d28) = 16;
    GAME_INT(0x004b8d2c) = 5;
    GAME_INT(0x004b8d30) = 48;
    GAME_INT(0x004b8d34) = 18;
    int down = GAME_INT(0x004290d0) != 0;
    int pressed = down && !previous_down;
    previous_down = down;
    ((DialogDraw)0x0040a970)(0);
    if (GAME_INT(0x004b8d38) == 4) {
        if (((DialogAnimate)0x0040b160)(0)) {
            ((DialogDraw)0x0040b220)(0);
            previous_down = 0;
        }
        return;
    }
    if (GAME_INT(0x004b8d38) != 2 || !((DialogAnimate)0x0040b060)(0)) return;

    /* Read the game's renderer-adjusted cursor, including its window scaling. */
    typedef BOOL (WINAPI *CursorPosition)(LPPOINT);
    POINT cursor = {-1, -1};
    (*(CursorPosition *)0x00419114)(&cursor);
    BOOL interactive = GAME_INT(0x004b8d70) == 1 && GAME_INT(0x004b8de0) == 1 &&
                       GAME_INT(0x004b8e18) == 1;
    int hover = -1;
    if (interactive && cursor.x > GAME_INT(0x004b8d28) * 8 &&
        cursor.x < (GAME_INT(0x004b8d28) + GAME_INT(0x004b8d30)) * 8) {
        for (int i = 0; i < 6; ++i) {
            int top = (GAME_INT(0x004b8d2c) + rows[i]) * 16;
            if (cursor.y > top && cursor.y < top + 16) hover = i;
        }
    }
    if (pressed && hover >= 0) {
        if (hover == 3) {
            switch_sound_pack();
        } else if (hover == 4) {
            previous_down = 0;
            editor_open();
            return;
        } else if (hover == 5) {
            play_sound(13);
            GAME_INT(0x004b8d38) = 4;
        } else {
            static const uintptr_t children[] = {0x004b8d70, 0x004b8de0, 0x004b8e18};
            play_sound(12);
            GAME_INT(children[hover]) = 2;
        }
    }
    const char *labels[] = {"ADJUST VOLUME", "RESET YOUR DATA", "DISPLAY BROKEN BLOCKS",
        (selected_pack ? "SOUND PACK: ARCADE" : "SOUND PACK: ORIGINAL"), "LEVEL EDITOR", "CLOSE"};
    draw_option_text(1, "OPTION", 2);
    for (int i = 0; i < 6; ++i) draw_option_text(rows[i], labels[i], hover == i);
    if (cursor.x >= 0 && cursor.x <= 624 && cursor.y >= 0 && cursor.y <= 464) {
        RECT source = {112, 144, 128, 160};
        IDirectDrawSurface_BltFast(*(LPDIRECTDRAWSURFACE *)0x004baf38,
            cursor.x, cursor.y, *(LPDIRECTDRAWSURFACE *)0x004baf3c, &source,
            DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT);
    }
}

static BOOL write_branch(BYTE *site, BYTE opcode, uintptr_t target)
{
    DWORD protection;
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &protection)) return FALSE;
    int32_t distance = (int32_t)(target - (uintptr_t)(site + 5));
    site[0] = opcode;
    memcpy(site + 1, &distance, sizeof(distance));
    DWORD unused;
    BOOL restored = VirtualProtect(site, 5, protection, &unused);
    return FlushInstructionCache(GetCurrentProcess(), site, 5) && restored;
}

static BOOL install_sound_options(void)
{
    static const BYTE options_entry[5] = {0x83, 0xec, 0x38, 0x53, 0x56};
    if (memcmp((void *)0x0040a5c0, options_entry, sizeof(options_entry)) != 0)
        return FALSE;
    for (unsigned int i = 0; i < 20; ++i) {
        const BYTE *site = (const BYTE *)sound_calls[i];
        int32_t distance;
        memcpy(&distance, site + 1, sizeof(distance));
        if (site[0] != 0xe8 || (uintptr_t)(site + 5) + distance != 0x0040db50)
            return FALSE;
    }
    if (!initialize_sound_pack()) return FALSE;
    for (unsigned int i = 0; i < 20; ++i)
        if (!write_branch((BYTE *)sound_calls[i], 0xe8, (uintptr_t)load_pack_sound))
            return FALSE;
    return write_branch((BYTE *)0x0040a5c0, 0xe9, (uintptr_t)draw_options);
}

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
        if (!install_sound_options()) return E_FAIL;
        if (!editor_install(game_directory)) return E_FAIL;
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
