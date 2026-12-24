#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"

#define GI(a) (*(int *)(a))
#define RENDERER_TOGGLE_FULLSCREEN (WM_APP + 117) /* cnc-ddraw: wParam 1 = full screen, 2 = window */

/* What OPTIONS edits. Nothing here is written until SAVE. */
typedef struct {
    int fullscreen, width, filter, renderer, debris, limit_moves, pack, bgm, se;
} Settings;

static const Settings defaults = {0, 960, 0, 0, 1, 1, 0, 1, 1};
static const char *const filter_labels[] = {"SMOOTH", "SOFT", "SHARP", "LANCZOS", "XBR"};
static const char *const filter_keys[] = {"smooth", "soft", "sharp", "lanczos", "xbr"};
static const char *const filter_shaders[] = {"", "Bilinear", "Nearest neighbor", "Lanczos", "xBR-lv2"};
static const char *const renderer_labels[] = {"OPENGL", "DIRECT3D 9", "GDI"};
static const char *const renderer_keys[] = {"opengl", "direct3d9", "gdi"};
static const char *const pack_labels[] = {"ORIGINAL", "ARCADE", "CUSTOM"};
static const char *const categories[] = {"DISPLAY", "SOUND", "OTHER"};

static char settings_path[MAX_PATH], renderer_path[MAX_PATH];
static Settings working, opened;
static int active, closing, category, previous_down, defaults_pending;
static DWORD fullscreen_changed;
static PanelAnimation tabs_panel, items_panel, prompt_panel;
enum { PROMPT_NONE, PROMPT_UNSAVED, PROMPT_RESTART };
static int prompt, close_after_prompt, restart_after_prompt;

/* A narrow panel of categories and buttons beside a wide one holding the settings. */
enum {
    TABS_X = 32, ITEMS_X = 208, PANEL_Y = 80, TABS_WIDTH = 176, ITEMS_WIDTH = 400, PANEL_HEIGHT = 320,
    TABS_CENTER = 120, ITEMS_CENTER = 408, HEADING_Y = 88, TAB_Y = 136, ITEM_Y = 136,
    BUTTON_Y = 296, NOTE_Y = 296, HINT_Y = 356
};

static HWND window(void) { return *(HWND *)0x0049d29c; }

static int lookup(const char *value, const char *const *keys, int count, int fallback)
{
    for (int i = 0; i < count; ++i) if (!_stricmp(value, keys[i])) return i;
    return fallback;
}

static void renderer_set(const char *key, const char *value)
{
    char current[64];
    GetPrivateProfileStringA("ddraw", key, "\x01", current, sizeof(current), renderer_path);
    if (strcmp(current, value)) WritePrivateProfileStringA("ddraw", key, value, renderer_path);
}

/* Largest 4:3 step of 320x240 that fits the work area, given the size of the window frame. */
static int largest_width(const RECT *work, int frame_width, int frame_height)
{
    int width = 640;
    while (width + 320 + frame_width <= work->right - work->left &&
           (width + 320) * 3 / 4 + frame_height <= work->bottom - work->top) width += 320;
    return width;
}

static void read_saved(Settings *saved)
{
    char value[32];
    *saved = defaults;
    saved->fullscreen = GetPrivateProfileIntA("Display", "Fullscreen", 0, settings_path) != 0;
    saved->width = (int)GetPrivateProfileIntA("Display", "Width", 960, settings_path) / 320 * 320;
    if (saved->width < 640) saved->width = 640;
    GetPrivateProfileStringA("Display", "Scaling", "", value, sizeof(value), settings_path);
    if (!value[0]) {
        /* Not chosen in the game yet: show what ddraw.ini asks for. */
        GetPrivateProfileStringA("ddraw", "shader", "", value, sizeof(value), renderer_path);
        saved->filter = lookup(value, filter_shaders, 5, 0);
    } else saved->filter = lookup(value, filter_keys, 5, 0);
    GetPrivateProfileStringA("Display", "Renderer", "", value, sizeof(value), settings_path);
    if (!value[0]) GetPrivateProfileStringA("ddraw", "renderer", "opengl", value, sizeof(value), renderer_path);
    saved->renderer = lookup(value, renderer_keys, 3, 0);
    saved->debris = GI(0x004b8fd8) != 0; /* kept in the game's own data file */
    saved->limit_moves = input_limit_moves();
    saved->pack = audio_pack(); saved->bgm = audio_category(0); saved->se = audio_category(1);
}

/* Before the renderer loads: put the display settings saved in the game into ddraw.ini.
   A size that no longer fits the screen falls back to the largest one that does. */
void options_startup(const char *directory)
{
    char value[32];
    RECT work = {0, 0, 640, 480};
    if (strlen(directory) + 24 >= MAX_PATH) return;
    sprintf_s(settings_path, MAX_PATH, "%sblock130-modern.ini", directory);
    sprintf_s(renderer_path, MAX_PATH, "%sddraw.ini", directory);
    GetPrivateProfileStringA("Display", "Width", "", value, sizeof(value), settings_path);
    if (value[0]) {
        int width = atoi(value) / 320 * 320, limit;
        SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
        limit = largest_width(&work, GetSystemMetrics(SM_CXSIZEFRAME) * 2 + 16,
                              GetSystemMetrics(SM_CYCAPTION) + GetSystemMetrics(SM_CYSIZEFRAME) * 2 + 16);
        if (width < 640) width = 640;
        if (width > limit) width = limit;
        sprintf_s(value, sizeof(value), "%d", width); renderer_set("width", value);
        sprintf_s(value, sizeof(value), "%d", width * 3 / 4); renderer_set("height", value);
    }
    GetPrivateProfileStringA("Display", "Fullscreen", "", value, sizeof(value), settings_path);
    if (value[0]) renderer_set("fullscreen", atoi(value) ? "true" : "false");
    GetPrivateProfileStringA("Display", "Renderer", "", value, sizeof(value), settings_path);
    if (value[0]) renderer_set("renderer", renderer_keys[lookup(value, renderer_keys, 3, 0)]);
    GetPrivateProfileStringA("Display", "Scaling", "", value, sizeof(value), settings_path);
    if (value[0]) {
        int filter = lookup(value, filter_keys, 5, 0);
        renderer_set("shader", filter_shaders[filter]);
        renderer_set("d3d9_filter", filter == 2 ? "0" : "1"); /* Direct3D 9 has only sharp or soft here */
    }
}

static int is_fullscreen(void) { return !(GetWindowLongA(window(), GWL_STYLE) & WS_CAPTION); }

static int window_metrics(int *client_width, int *limit, RECT *work, int *frame_width, int *frame_height)
{
    WINDOWINFO info = {sizeof(info)};
    MONITORINFO monitor = {sizeof(monitor)};
    if (!GetWindowInfo(window(), &info) ||
        !GetMonitorInfoA(MonitorFromWindow(window(), MONITOR_DEFAULTTONEAREST), &monitor)) return 0;
    *client_width = info.rcClient.right - info.rcClient.left;
    *frame_width = (info.rcWindow.right - info.rcWindow.left) - *client_width;
    *frame_height = (info.rcWindow.bottom - info.rcWindow.top) - (info.rcClient.bottom - info.rcClient.top);
    *work = monitor.rcWork;
    *limit = largest_width(work, *frame_width, *frame_height);
    return 1;
}

static void resize_window(int width)
{
    int current, limit, frame_width, frame_height;
    RECT work;
    if (!window_metrics(&current, &limit, &work, &frame_width, &frame_height) || current == width) return;
    int outer_width = width + frame_width, outer_height = width * 3 / 4 + frame_height;
    int x = work.left + (work.right - work.left - outer_width) / 2;
    int y = work.top + (work.bottom - work.top - outer_height) / 2;
    RECT target = {x, y, x + outer_width, y + outer_height};
    /* The renderer rebuilds its output only at the end of a size drag, so this is sent as one:
       WM_SIZING stops its drawing thread and WM_EXITSIZEMOVE restarts it at the new size. */
    SendMessageA(window(), WM_ENTERSIZEMOVE, 0, 0);
    SendMessageA(window(), WM_SIZING, WMSZ_BOTTOMRIGHT, (LPARAM)&target);
    HDWP move = BeginDeferWindowPos(1); /* the renderer ignores a plain SetWindowPos on this window */
    if (move) move = DeferWindowPos(move, window(), NULL, x, y, outer_width, outer_height,
                                    SWP_NOZORDER | SWP_NOACTIVATE);
    if (move) EndDeferWindowPos(move);
    SendMessageA(window(), WM_EXITSIZEMOVE, 0, 0);
}

/* Everything that can change while the game runs. Renderer and scaling wait for the next start. */
static void apply(const Settings *settings)
{
    if (settings->fullscreen != is_fullscreen()) {
        PostMessageA(window(), RENDERER_TOGGLE_FULLSCREEN, settings->fullscreen ? 1 : 2, 0);
        fullscreen_changed = GetTickCount();
    } else if (!settings->fullscreen) resize_window(settings->width);
    GI(0x004b8fd8) = settings->debris;
    input_set_limit_moves(settings->limit_moves);
    audio_set_pack(settings->pack, 0);
    audio_set_category(0, settings->bgm, 0);
    audio_set_category(1, settings->se, 0);
}

static void put(const char *section, const char *key, const char *value)
{
    WritePrivateProfileStringA(section, key, value, settings_path);
}

static void open_prompt(int kind)
{
    prompt = kind; ui_begin_panel(&prompt_panel);
    GI(0x004290d0) = 0; previous_down = 0;
    ui_sound(kind == PROMPT_UNSAVED ? 12 : 12, 0);
}

static void save(void)
{
    char value[16];
    int restart = working.renderer != opened.renderer || working.filter != opened.filter;
    apply(&working);
    put("Display", "Fullscreen", working.fullscreen ? "1" : "0");
    sprintf_s(value, sizeof(value), "%d", working.width); put("Display", "Width", value);
    put("Display", "Scaling", filter_keys[working.filter]);
    put("Display", "Renderer", renderer_keys[working.renderer]);
    put("Input", "LimitMouseMoves", working.limit_moves ? "1" : "0");
    audio_set_pack(working.pack, 1);
    audio_set_category(0, working.bgm, 1);
    audio_set_category(1, working.se, 1);
    opened = working; defaults_pending = 0;
    restart_after_prompt = restart;
}

static void start_close(void)
{
    closing = 1; tabs_panel.phase = items_panel.phase = 2;
    GI(0x004290d0) = 0; ui_sound(13, 0);
}

static void request_close(void)
{
    if (memcmp(&working, &opened, sizeof(working))) { close_after_prompt = 0; open_prompt(PROMPT_UNSAVED); }
    else start_close();
}

/* The original RESET YOUR DATA window stays open after YES and resets again on every frame the
   button is held. This runs it and closes it once it has reset, and lets the reset take the
   saved TIME TRIAL run with it. */
void __cdecl options_reset_dialog(void)
{
    int *last_place = (int *)(0x004b8ef4 + 49 * 4), kept = *last_place;
    *last_place = -1; /* a reset writes 10 here */
    ((void (__cdecl *)(void))0x00407b60)();
    if (*last_place == -1) { *last_place = kept; return; }
    GI(0x004b8de0) = 4; GI(0x004290d0) = 0;
    run_forget();
    working.debris = opened.debris = GI(0x004b8fd8) != 0; /* reset turns the effect back on */
}

/* ESC or the right button. */
void options_back(void)
{
    if (!active || closing) return;
    if (prompt) { if (prompt_panel.phase != 2) { prompt_panel.phase = 2; ui_sound(13, 0); } }
    else request_close();
}

static void draw_prompt(POINT cursor, int pressed)
{
    int unsaved = prompt == PROMPT_UNSAVED;
    int ready = unsaved ? ui_panel(&prompt_panel, 176, 136, 288, 224) : ui_panel(&prompt_panel, 112, 152, 416, 176);
    if (prompt_panel.phase == 3) {
        prompt = PROMPT_NONE; previous_down = 1;
        if (restart_after_prompt) { restart_after_prompt = 0; open_prompt(PROMPT_RESTART); }
        else if (close_after_prompt) { close_after_prompt = 0; start_close(); }
        return;
    }
    if (!ready) return;
    if (unsaved) {
        static const char *const labels[] = {"SAVE", "DISCARD", "CANCEL"};
        ui_centered(320, 152, "UNSAVED CHANGES", 2);
        ui_centered(320, 184, "SAVE BEFORE", 0);
        ui_centered(320, 208, "CLOSING?", 0);
        for (int i = 0; i < 3; ++i) {
            int y = 256 + i * 32, hover = ui_hit(cursor, 216, y, 208, 16);
            ui_centered(320, y, labels[i], hover);
            if (!pressed || !hover) continue;
            if (i == 0) save();
            if (i == 1) { working = opened; defaults_pending = 0; apply(&working); }
            prompt_panel.phase = 2;
            /* SAVE and DISCARD leave OPTIONS: both layers close together, unless the restart
               notice still has to be shown first. */
            if (i != 2 && !restart_after_prompt) start_close();
            else { close_after_prompt = i != 2; ui_sound(13, 0); }
            return;
        }
    } else {
        int hover = ui_hit(cursor, 144, 288, 352, 16);
        ui_centered(320, 168, "SETTINGS SAVED", 2);
        ui_centered(320, 208, "RENDERER AND SCALING CHANGE", 0);
        ui_centered(320, 232, "THE NEXT TIME THE GAME STARTS", 0);
        ui_centered(320, 288, "OK", hover);
        if (pressed && hover) { prompt_panel.phase = 2; ui_sound(13, 0); }
    }
}

static void next_width(void)
{
    int current, limit, frame_width, frame_height;
    RECT work;
    if (working.fullscreen) return;
    if (!window_metrics(&current, &limit, &work, &frame_width, &frame_height)) return;
    working.width = working.width / 320 * 320 + 320;
    if (working.width > limit || working.width < 640) working.width = 640;
}

static void draw_items(POINT cursor, int down, int pressed, int interactive)
{
    char labels[5][40];
    int count = 0;
    if (category == 0) {
        sprintf_s(labels[0], 40, "FULL SCREEN: %s", working.fullscreen ? "ON" : "OFF");
        if (working.fullscreen) strcpy_s(labels[1], 40, "WINDOW SIZE: FULL SCREEN");
        else sprintf_s(labels[1], 40, "WINDOW SIZE: %d X %d", working.width, working.width * 3 / 4);
        sprintf_s(labels[2], 40, "SCALING: %s", filter_labels[working.filter]);
        sprintf_s(labels[3], 40, "RENDERER: %s", renderer_labels[working.renderer]);
        sprintf_s(labels[4], 40, "BREAK EFFECT: %s", working.debris ? "ON" : "OFF");
        count = 5;
    } else if (category == 1) {
        labels[0][0] = 0;
        sprintf_s(labels[1], 40, "BGM: %s", working.bgm ? "ON" : "OFF");
        sprintf_s(labels[2], 40, "SE: %s", working.se ? "ON" : "OFF");
        sprintf_s(labels[3], 40, "SOUND PACK: %s", pack_labels[working.pack]);
        strcpy_s(labels[4], 40, "TEST");
        count = 5;
        audio_draw_slider(ITEMS_CENTER, ITEM_Y, &cursor, interactive && down);
    } else {
        sprintf_s(labels[0], 40, "MOUSE MOVE LIMIT: %s", working.limit_moves ? "ON" : "OFF");
        strcpy_s(labels[1], 40, "RESET YOUR DATA");
        count = 2;
    }
    if (category == 0) {
        /* Not a choice: says what the row above it does. */
        ui_centered(ITEMS_CENTER, NOTE_Y, "Turn off effect", 0);
        ui_centered(ITEMS_CENTER, NOTE_Y + 20, "for better performance.", 0);
    }
    for (int i = 0; i < count; ++i) {
        int y = ITEM_Y + i * 32;
        if (!labels[i][0]) continue;
        int hover = interactive && ui_hit(cursor, ITEMS_CENTER - 168, y, 336, 16);
        ui_centered(ITEMS_CENTER, y, labels[i], hover);
        if (!pressed || !hover) continue;
        int live = 1;
        if (category != 1 || i != 4) ui_sound(12, 0); /* TEST plays only its own sound */
        if (category == 0) {
            if (i == 0) working.fullscreen = !working.fullscreen;
            if (i == 1) next_width();
            if (i == 2) { working.filter = (working.filter + 1) % 5; live = 0; }
            if (i == 3) { working.renderer = (working.renderer + 1) % 3; live = 0; }
            if (i == 4) working.debris = !working.debris;
        } else if (category == 1) {
            if (i == 1) working.bgm = !working.bgm;
            if (i == 2) working.se = !working.se;
            if (i == 3) working.pack = (working.pack + 1) % 3;
            if (i == 4) { audio_test(); live = 0; }
        } else {
            if (i == 0) working.limit_moves = !working.limit_moves;
            if (i == 1) { GI(0x004b8de0) = 2; live = 0; }
        }
        /* After DEFAULTS nothing is applied until SAVE, so the whole set arrives together. */
        if (live && !defaults_pending) apply(&working);
        GI(0x004290d0) = 0;
    }
}

void __cdecl options_draw(void)
{
    if (GI(0x004b8d38) == 1) { active = 0; return; }
    if (!active) {
        int current, limit, frame_width, frame_height;
        RECT work;
        active = 1; closing = prompt = category = defaults_pending = 0;
        close_after_prompt = restart_after_prompt = 0;
        read_saved(&working);
        working.fullscreen = is_fullscreen();
        if (!working.fullscreen && window_metrics(&current, &limit, &work, &frame_width, &frame_height))
            working.width = current;
        opened = working;
        ui_begin_panel(&tabs_panel); ui_begin_panel(&items_panel);
        previous_down = 1;
    }
    GI(0x004b8d38) = 2;
    int down = GI(0x004290d0) != 0, pressed = down && !previous_down;
    previous_down = down;
    int ready = 1;
    if (tabs_panel.phase != 3) ready &= ui_panel(&tabs_panel, TABS_X, PANEL_Y, TABS_WIDTH, PANEL_HEIGHT);
    if (items_panel.phase != 3) ready &= ui_panel(&items_panel, ITEMS_X, PANEL_Y, ITEMS_WIDTH, PANEL_HEIGHT);
    if (closing) {
        if (prompt) {
            if (prompt == PROMPT_UNSAVED) ui_panel(&prompt_panel, 176, 136, 288, 224);
            else ui_panel(&prompt_panel, 112, 152, 416, 176);
            if (prompt_panel.phase == 3) prompt = PROMPT_NONE;
        }
        if (!prompt && tabs_panel.phase == 3 && items_panel.phase == 3) {
            ((void (__cdecl *)(int))0x0040b220)(0);
            active = 0;
        }
        return;
    }
    if (!ready) return;

    POINT cursor = {-1, -1};
    (*(BOOL (WINAPI **)(LPPOINT))0x00419114)(&cursor);
    int interactive = !prompt && GI(0x004b8de0) == 1;
    /* Alt+Enter changes the window behind the panel's back. */
    if (!prompt && !defaults_pending && GetTickCount() - fullscreen_changed > 700)
        working.fullscreen = is_fullscreen();

    ui_centered(TABS_CENTER, HEADING_Y, "OPTION", 2);
    for (int i = 0; i < 3; ++i) {
        int y = TAB_Y + i * 32;
        int hover = interactive && ui_hit(cursor, TABS_CENTER - 72, y, 144, 16);
        ui_centered(TABS_CENTER, y, categories[i], category == i ? 2 : hover);
        if (pressed && hover && category != i) { category = i; ui_sound(12, 0); GI(0x004290d0) = 0; }
    }
    ui_centered(ITEMS_CENTER, HEADING_Y, categories[category], 2);
    draw_items(cursor, down, pressed, interactive);
    if (defaults_pending) ui_centered(ITEMS_CENTER, HINT_Y, "PRESS SAVE TO APPLY", 0);

    static const char *const buttons[] = {"SAVE", "DEFAULTS", "CLOSE"};
    for (int i = 0; i < 3; ++i) {
        int y = BUTTON_Y + i * 32;
        int hover = interactive && ui_hit(cursor, TABS_CENTER - 64, y, 128, 16);
        ui_centered(TABS_CENTER, y, buttons[i], hover);
        if (!pressed || !hover) continue;
        GI(0x004290d0) = 0;
        if (i == 0) {
            save();
            if (restart_after_prompt) { restart_after_prompt = 0; open_prompt(PROMPT_RESTART); }
            else ui_sound(12, 0);
        } else if (i == 1) {
            working = defaults; defaults_pending = 1; ui_sound(12, 0);
        } else request_close();
        break;
    }
    if (prompt) draw_prompt(cursor, pressed);
    ui_cursor(cursor);
}
