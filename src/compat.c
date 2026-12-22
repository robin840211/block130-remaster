#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <ddraw.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "editor.h"
#include "audio_controls.h"

static HMODULE module;
static HMODULE renderer;
typedef HRESULT (WINAPI *DrawCreate)(GUID *, LPDIRECTDRAW *, IUnknown *);
static DrawCreate renderer_create;

#define GAME_INT(address) (*(int *)(address))
typedef int (WINAPI *SoundLoad)(unsigned int, LPCSTR);
typedef void (WINAPI *SoundFree)(unsigned int);
typedef int (WINAPI *SoundControl)(unsigned int, int);
typedef int (WINAPI *SoundStop)(unsigned int);
typedef int (WINAPI *MasterVolume)(int);
typedef HRESULT (WINAPI *BufferVolume)(void *, LONG);
typedef BOOL (WINAPI *CursorPosition)(LPPOINT);
typedef BOOL (WINAPI *CursorRestore)(int, int);
typedef void (__cdecl *DialogDraw)(int);
typedef void (__cdecl *GameDraw)(void);
typedef int (__cdecl *DialogAnimate)(int);
typedef void (__cdecl *TextDraw)(int, int, const char *, int);
typedef int (__cdecl *TextWidth)(const char *);

/* "custom" is the player's own folder; like the others it may be empty or absent. */
static const char *const pack_names[] = {"original", "arcade", "custom"};
static const char *const pack_labels[] = {
    "SOUND PACK: ORIGINAL", "SOUND PACK: ARCADE", "SOUND PACK: CUSTOM"};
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
static int category_enabled[2] = {1, 1};
static int slot_volumes[20];
static int volume_previous_down;
static int pause_previous_down;
static int freepause_previous_down;
static GameDraw original_freepause;

static int sound_category(unsigned int slot)
{
    return slot == 5 || (slot >= 15 && slot <= 18) ? 0 : 1;
}

static int apply_slot_volume(unsigned int slot, int volume)
{
    unsigned int count = *(unsigned int *)0x004bba74;
    BYTE *table = *(BYTE **)0x004bba70;
    if (slot >= count || !table) return 0;
    void *buffer = *(void **)(table + slot * 44);
    if (!buffer) return 0;
    if (slot < 20 && !category_enabled[sound_category(slot)]) volume = -10000;
    BufferVolume set_volume = *(BufferVolume *)(*(BYTE **)buffer + 0x3c);
    set_volume(buffer, volume);
    return 1;
}

static int WINAPI set_slot_volume(unsigned int slot, int volume)
{
    if (slot < 20) slot_volumes[slot] = volume;
    return apply_slot_volume(slot, volume);
}

static void toggle_category(int category)
{
    category_enabled[category] = !category_enabled[category];
    for (unsigned int slot = 0; slot < 20; ++slot)
        if (sound_category(slot) == category) apply_slot_volume(slot, slot_volumes[slot]);
    WritePrivateProfileStringA("Audio", category ? "SE" : "BGM",
        category_enabled[category] ? "1" : "0", settings_path);
}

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
    selected_pack = 0;
    for (int i = 0; i < 3; ++i)
        if (_stricmp(selection, pack_names[i]) == 0) selected_pack = i;
    category_enabled[0] = GetPrivateProfileIntA("Audio", "BGM", 1, settings_path) != 0;
    category_enabled[1] = GetPrivateProfileIntA("Audio", "SE", 1, settings_path) != 0;
    memcpy(slot_volumes, sound_volumes, sizeof(slot_volumes));
    return TRUE;
}

static int WINAPI load_pack_sound(unsigned int slot, LPCSTR original_path)
{
    (void)original_path;
    if (slot >= 20) return 0;
    char path[MAX_PATH];
    sprintf_s(path, MAX_PATH, "%swave\\%s\\%s", game_directory,
              pack_names[selected_pack], sound_names[slot]);
    int loaded = ((SoundLoad)0x0040db50)(slot, path);
    if (loaded) apply_slot_volume(slot, slot_volumes[slot]);
    return loaded;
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
    selected_pack = (selected_pack + 1) % 3;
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

static void draw_centered(int center, int y, const char *text, int style)
{
    int width = ((TextWidth)0x004028e0)(text);
    ((TextDraw)0x004026c0)(center - width / 2, y, text, style);
}

static int hit_row(const POINT *cursor, int center, int y, int half_width)
{
    return cursor->x > center - half_width && cursor->x < center + half_width &&
           cursor->y > y && cursor->y < y + 16;
}

static void draw_sprite(int x, int y, RECT source)
{
    if (x < 0 || y < 0 || x + source.right - source.left > 640 ||
        y + source.bottom - source.top > 480) return;
    IDirectDrawSurface_BltFast(*(LPDIRECTDRAWSURFACE *)0x004baf38,
        x, y, *(LPDIRECTDRAWSURFACE *)0x004baf3c, &source,
        DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT);
}

static void draw_cursor(const POINT *cursor)
{
    RECT source = {112, 144, 128, 160};
    draw_sprite(cursor->x, cursor->y, source);
}

void audio_draw_controls(int center, int slider_y, const POINT *cursor,
                         int down, int pressed)
{
    double *volume = (double *)0x004290b8;
    if (down && hit_row(cursor, center, slider_y, 136)) {
        int value = cursor->x - (center - 72);
        if (value < 0) value = 0;
        if (value > 128) value = 128;
        *volume = (double)value;
        int attenuation = (int)(-10000.0 * (1.0 - pow(*volume / 128.0, 0.1)));
        ((MasterVolume)0x0040e440)(attenuation);
    }
    RECT bar = {112, 160, 240, 176};
    RECT knob = {16, 144, 32, 160};
    draw_sprite(center - 64, slider_y, bar);
    draw_sprite(center - 72 + (int)*volume, slider_y, knob);
    ((TextDraw)0x004026c0)(center - 110, slider_y, "MIN", 0);
    ((TextDraw)0x004026c0)(center + 70, slider_y, "MAX", 0);
    for (int category = 0; category < 2; ++category) {
        int y = slider_y + 32 + category * 32;
        int hover = hit_row(cursor, center, y, 120);
        if (hover && pressed) toggle_category(category);
        const char *text = category ? (category_enabled[1] ? "SE: ON" : "SE: OFF") :
                                     (category_enabled[0] ? "BGM: ON" : "BGM: OFF");
        draw_centered(center, y, text, hover);
    }
}

static int dialog_frame(int id, int x, int y, int width, int height)
{
    uintptr_t base = 0x004b8d28 + (uintptr_t)id * 0x38;
    GAME_INT(base) = x;
    GAME_INT(base + 4) = y;
    GAME_INT(base + 8) = width;
    GAME_INT(base + 12) = height;
    ((DialogDraw)0x0040a970)(id);
    if (GAME_INT(base + 16) == 4) {
        if (((DialogAnimate)0x0040b160)(id)) ((DialogDraw)0x0040b220)(id);
        return 0;
    }
    return GAME_INT(base + 16) == 2 && ((DialogAnimate)0x0040b060)(id);
}

/* The ADJUST VOLUME child (dialog slot 1) used by OPTIONS and by every pause menu. */
int audio_volume_open(void) { return GAME_INT(0x004b8d70) != 1; }

void audio_volume_show(void)
{
    if (GAME_INT(0x004b8d70) != 1) return;
    play_sound(12);
    GAME_INT(0x004b8d70) = 2;
}

void audio_volume_close(void)
{
    if (GAME_INT(0x004b8d70) == 4) return;
    play_sound(13);
    GAME_INT(0x004b8d70) = 4;
    GAME_INT(0x004290d0) = 0;
}

void audio_volume_draw(const POINT *cursor, int down, int pressed)
{
    if (!dialog_frame(1, 22, 6, 36, 16)) return;
    draw_centered(320, 112, "ADJUST VOLUME", 2);
    audio_draw_controls(320, 160, cursor, down, pressed);
    int test = hit_row(cursor, 320, 272, 144);
    int close = hit_row(cursor, 320, 304, 144);
    draw_centered(320, 272, "TEST", test);
    draw_centered(320, 304, "CLOSE", close);
    if (pressed && test) play_sound(10);
    if (pressed && close) audio_volume_close();
}

static void __cdecl draw_volume(void)
{
    int down = GAME_INT(0x004290d0) != 0;
    int pressed = down && !volume_previous_down;
    volume_previous_down = down;
    POINT cursor = {-1, -1};
    (*(CursorPosition *)0x00419114)(&cursor);
    audio_volume_draw(&cursor, down, pressed);
    if (GAME_INT(0x004b8d70) == 2) draw_cursor(&cursor);
}

static void __cdecl draw_pause(void)
{
    int down = GAME_INT(0x004290d0) != 0;
    int pressed = down && !pause_previous_down;
    pause_previous_down = down;
    int closing = GAME_INT(0x004b8da8) == 4;
    if (GAME_INT(0x004b8da8) == 2) {
        ((SoundStop)0x0040df10)(5);
        ((SoundStop)0x0040df10)(18);
    }
    if (!dialog_frame(2, 16, 9, 48, 16)) {
        if (closing && GAME_INT(0x004b8da8) == 1)
            (*(CursorRestore *)0x00419110)(GAME_INT(0x004a1620), GAME_INT(0x004a1624));
        return;
    }
    POINT cursor = {-1, -1};
    (*(CursorPosition *)0x00419114)(&cursor);
    int interactive = GAME_INT(0x004b8d38) == 1 && GAME_INT(0x004b8e50) == 1 &&
                      GAME_INT(0x004b8ec0) == 1 && !audio_volume_open();
    draw_centered(320, 168, "PAUSE", 2);
    int adjust = interactive && hit_row(&cursor, 320, 224, 192);
    draw_centered(320, 224, "ADJUST VOLUME", adjust);
    if (adjust && pressed) {
        audio_volume_show();
        GAME_INT(0x004290d0) = 0;
    }
    static const int rows[] = {272, 304, 352};
    static const char *const labels[] = {"TRY AGAIN", "END GAME", "CANCEL"};
    for (int i = 0; i < 3; ++i) {
        int hover = interactive && hit_row(&cursor, 320, rows[i], 192);
        draw_centered(320, rows[i], labels[i], hover);
        if (!pressed || !hover) continue;
        play_sound(i == 2 ? 13u : 14u);
        GAME_INT(0x004b8da8) = 4;
        GAME_INT(0x004290d0) = 0;
        if (i == 0) {
            ((void (__cdecl *)(void))0x004012d0)();
            GAME_INT(0x00421308) = 2;
        } else if (i == 1) {
            run_leave_save();
            GAME_INT(0x004baf20) = 0;
            GAME_INT(0x00428f70) = 0;
            GAME_INT(0x00421308) = 0x40;
        } else if (GAME_INT(0x00421308) == 1) {
            ((SoundControl)0x0040de80)(GAME_INT(0x004b8fcc) > 0 ? 18u : 5u, 1);
        }
        break;
    }
    if (audio_volume_open()) audio_volume_draw(&cursor, down, pressed);
    draw_cursor(&cursor);
}

static void __cdecl draw_freepause(void)
{
    int down = GAME_INT(0x004290d0) != 0;
    int pressed = down && !freepause_previous_down;
    freepause_previous_down = down;
    int child = audio_volume_open();
    GAME_INT(0x004b8e4c) = 28;
    /* The stage rows ignore the mouse while the volume window is in front. */
    if (child) GAME_INT(0x004290d0) = 0;
    original_freepause();
    if (child) GAME_INT(0x004290d0) = down;
    if (GAME_INT(0x004b8e50) != 2 ||
        *(double *)0x004b8e58 < GAME_INT(0x004b8e48) * 4.0 - 8.0 ||
        *(double *)0x004b8e60 < GAME_INT(0x004b8e4c) * 8.0 - 8.0) return;
    POINT cursor = {-1, -1};
    (*(CursorPosition *)0x00419114)(&cursor);
    int center = GAME_INT(0x004b8e40) * 8 + GAME_INT(0x004b8e48) * 4;
    int adjust = !child && hit_row(&cursor, center, 384, 120);
    draw_centered(center, 384, "ADJUST VOLUME", adjust);
    if (adjust && pressed) {
        audio_volume_show();
        GAME_INT(0x004290d0) = 0;
    }
    if (child) audio_volume_draw(&cursor, down, pressed);
    draw_cursor(&cursor);
}

static void __cdecl draw_options(void)
{
    static const int rows[] = {3, 5, 7, 9, 12};
    GAME_INT(0x004b8d28) = 16;
    GAME_INT(0x004b8d2c) = 6;
    GAME_INT(0x004b8d30) = 48;
    GAME_INT(0x004b8d34) = 15;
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
    POINT cursor = {-1, -1};
    (*(CursorPosition *)0x00419114)(&cursor);
    BOOL interactive = GAME_INT(0x004b8d70) == 1 && GAME_INT(0x004b8de0) == 1 &&
                       GAME_INT(0x004b8e18) == 1;
    int hover = -1;
    if (interactive && cursor.x > GAME_INT(0x004b8d28) * 8 &&
        cursor.x < (GAME_INT(0x004b8d28) + GAME_INT(0x004b8d30)) * 8) {
        for (int i = 0; i < 5; ++i) {
            int top = (GAME_INT(0x004b8d2c) + rows[i]) * 16;
            if (cursor.y > top && cursor.y < top + 16) hover = i;
        }
    }
    if (pressed && hover >= 0) {
        if (hover == 3) {
            switch_sound_pack();
        } else if (hover == 4) {
            play_sound(13);
            GAME_INT(0x004b8d38) = 4;
        } else {
            static const uintptr_t children[] = {0x004b8d70, 0x004b8de0, 0x004b8e18};
            play_sound(12);
            GAME_INT(children[hover]) = 2;
        }
    }
    const char *labels[] = {"ADJUST VOLUME", "RESET YOUR DATA", "DISPLAY BROKEN BLOCKS",
        pack_labels[selected_pack], "CLOSE"};
    draw_option_text(1, "OPTION", 2);
    for (int i = 0; i < 5; ++i) draw_option_text(rows[i], labels[i], hover == i);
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

static BOOL patch_byte(uintptr_t address, BYTE expected, BYTE value)
{
    BYTE *site = (BYTE *)address;
    DWORD protection, unused;
    if (*site != expected || !VirtualProtect(site, 1, PAGE_EXECUTE_READWRITE, &protection))
        return FALSE;
    *site = value;
    BOOL restored = VirtualProtect(site, 1, protection, &unused);
    return FlushInstructionCache(GetCurrentProcess(), site, 1) && restored;
}

static BOOL install_sound_options(void)
{
    static const BYTE options_entry[5] = {0x83, 0xec, 0x38, 0x53, 0x56};
    static const BYTE volume_entry[5] = {0x55, 0x8b, 0xec, 0x83, 0xe4};
    static const BYTE pause_entry[5] = {0x83, 0xec, 0x30, 0x53, 0x56};
    static const BYTE freepause_entry[5] = {0x83, 0xec, 0x7c, 0x53, 0x56};
    static const BYTE slot_volume_entry[5] = {0x8b, 0x44, 0x24, 0x04, 0x8b};
    if (memcmp((void *)0x0040a5c0, options_entry, sizeof(options_entry)) != 0)
        return FALSE;
    if (memcmp((void *)0x0040a120, volume_entry, sizeof(volume_entry)) != 0 ||
        memcmp((void *)0x004099e0, pause_entry, sizeof(pause_entry)) != 0 ||
        memcmp((void *)0x004085d0, freepause_entry, sizeof(freepause_entry)) != 0 ||
        memcmp((void *)0x0040e3b0, slot_volume_entry, sizeof(slot_volume_entry)) != 0)
        return FALSE;
    for (unsigned int i = 0; i < 20; ++i) {
        const BYTE *site = (const BYTE *)sound_calls[i];
        int32_t distance;
        memcpy(&distance, site + 1, sizeof(distance));
        if (site[0] != 0xe8 || (uintptr_t)(site + 5) + distance != 0x0040db50)
            return FALSE;
    }
    if (!initialize_sound_pack()) return FALSE;
    BYTE *trampoline = (BYTE *)VirtualAlloc(NULL, 10, MEM_COMMIT | MEM_RESERVE,
                                           PAGE_READWRITE);
    if (!trampoline) return FALSE;
    memcpy(trampoline, freepause_entry, sizeof(freepause_entry));
    trampoline[5] = 0xe9;
    int32_t continuation = (int32_t)(0x004085d5 - (uintptr_t)(trampoline + 10));
    memcpy(trampoline + 6, &continuation, sizeof(continuation));
    DWORD old_protection;
    if (!VirtualProtect(trampoline, 10, PAGE_EXECUTE_READ, &old_protection) ||
        !FlushInstructionCache(GetCurrentProcess(), trampoline, 10)) return FALSE;
    original_freepause = (GameDraw)trampoline;
    /* Move the stage panel's CANCEL row (hit test and label) down one row. */
    if (!patch_byte(0x0040861e, 0x18, 0x19) || !patch_byte(0x00408d76, 0x18, 0x19)) return FALSE;
    /* Name entry: OK moves down one row (hit row and text) so that SPACE, BACK SPACE, the added
       MAIN MENU and OK are two rows apart. */
    if (!patch_byte(0x0040b42a, 0x1b, 0x1c) || !patch_byte(0x0040baf0, 0xb0, 0xc0)) return FALSE;
    for (unsigned int i = 0; i < 20; ++i)
        if (!write_branch((BYTE *)sound_calls[i], 0xe8, (uintptr_t)load_pack_sound))
            return FALSE;
    return write_branch((BYTE *)0x0040e3b0, 0xe9, (uintptr_t)set_slot_volume) &&
           write_branch((BYTE *)0x0040a120, 0xe9, (uintptr_t)draw_volume) &&
           write_branch((BYTE *)0x004099e0, 0xe9, (uintptr_t)draw_pause) &&
           write_branch((BYTE *)0x004085d0, 0xe9, (uintptr_t)draw_freepause) &&
           write_branch((BYTE *)0x0040a5c0, 0xe9, (uintptr_t)draw_options);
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
