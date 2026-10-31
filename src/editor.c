#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <ddraw.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "editor.h"
#include "level_file.h"
#include "original_layout.h"

#define GI(a) (*(int *)(a))
typedef void (__cdecl *GameVoid)(void);
typedef int (__cdecl *GameFrame)(void);
typedef void (__cdecl *GameDialog)(int);
typedef void (__cdecl *GameText)(int, int, const char *, int);
typedef int (__cdecl *GameWidth)(const char *);
typedef int (WINAPI *GameStop)(unsigned int);
typedef BOOL (WINAPI *GameCursor)(LPPOINT);

static const int types[] = {0,1,2,5,6,7,9,10,12,13,14,15,16};
static Level draft;
static int initialized, editing, trial, brush;
static int left_down, right_down, was_down, name_focus, replace_name;
static char level_name[25] = "untitled";
static char notice[64];
static char custom_directory[MAX_PATH];
static WNDPROC previous_proc;
static char (*files)[25];
static size_t file_count, file_page;
static int browsing;
static int wait_for_release;
static unsigned int navigation_keys;

static struct {
    BYTE ranking[0x3e80], total_ranking[0x140];
    int times[50], places[50];
    int elapsed, rank, unlock, stage, mode;
} saved;

static void text(int x, int y, const char *value, int style)
{
    ((GameText)0x004026c0)(x, y, value, style);
}

static void centered(int x, int y, const char *value, int style)
{
    text(x - ((GameWidth)0x004028e0)(value) / 2, y, value, style);
}

static void fill(int x, int y, int width, int height, DWORD color)
{
    RECT rect = {x, y, x + width, y + height};
    DDBLTFX fx = {0};
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = color;
    IDirectDrawSurface_Blt(*(LPDIRECTDRAWSURFACE *)0x004baf38, &rect,
                          NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
}

static void sprite(int x, int y, RECT source)
{
    IDirectDrawSurface_BltFast(*(LPDIRECTDRAWSURFACE *)0x004baf38, x, y,
        *(LPDIRECTDRAWSURFACE *)0x004baf3c, &source, DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT);
}

static void block_sprite(int x, int y, int type)
{
    RECT source = {type * 32, 176, type * 32 + 32, 192};
    if (type == 6 || type == 9) {
        RECT icon = {type == 6 ? 16 : 144, 144, type == 6 ? 32 : 160, 160};
        sprite(x + 8, y, icon);
    }
    sprite(x, y, source);
}

static void cursor_sprite(POINT point)
{
    if (point.x >= 0 && point.x <= 624 && point.y >= 0 && point.y <= 464) {
        RECT source = {112,144,128,160};
        sprite(point.x, point.y, source);
    }
}

static int hit(POINT p, int x, int y, int width, int height)
{
    return p.x >= x && p.x < x + width && p.y >= y && p.y < y + height;
}

static void stop_audio(void)
{
    for (unsigned int i = 0; i < 20; ++i) ((GameStop)0x0040df10)(i);
}

static void reset_input(void)
{
    left_down = right_down = was_down = 0;
    GI(0x004290d0) = 0;
}

static void snapshot(void)
{
    memcpy(saved.ranking, (void *)0x0041d488, sizeof(saved.ranking));
    memcpy(saved.total_ranking, (void *)0x00428f78, sizeof(saved.total_ranking));
    memcpy(saved.times, (void *)0x004251a0, sizeof(saved.times));
    memcpy(saved.places, (void *)0x004b8ef4, sizeof(saved.places));
    saved.elapsed = GI(0x0041d47c); saved.rank = GI(0x0049d298);
    saved.unlock = GI(0x0041ce54); saved.stage = GI(0x00425268);
    saved.mode = GI(0x0049d284);
}

static void finish_trial(const char *message)
{
    if (!trial) return;
    stop_audio();
    memcpy((void *)0x0041d488, saved.ranking, sizeof(saved.ranking));
    memcpy((void *)0x00428f78, saved.total_ranking, sizeof(saved.total_ranking));
    memcpy((void *)0x004251a0, saved.times, sizeof(saved.times));
    memcpy((void *)0x004b8ef4, saved.places, sizeof(saved.places));
    GI(0x0041d47c) = saved.elapsed; GI(0x0049d298) = saved.rank;
    GI(0x0041ce54) = saved.unlock; GI(0x00425268) = saved.stage;
    GI(0x0049d284) = saved.mode;
    GI(0x00498444) = 0;
    GI(0x00421308) = 0x200;
    GI(0x004baf20) = GI(0x004baf24) = 0;
    GI(0x00428f60) = (int)GetTickCount();
    trial = 0; editing = 1;
    reset_input();
    strcpy_s(notice, sizeof(notice), message);
}

static int solid(int type) { return type >= 0 && (type < 12 || type > 15); }

static void start_trial(void)
{
    if (!level_validate(&draft, notice, sizeof(notice))) return;
    snapshot();
    stop_audio();
    GI(0x00425268) = 0;
    GI(0x0049d284) = 2;
    ((GameVoid)0x004012d0)();
    Block130OriginalBlock *blocks = (Block130OriginalBlock *)0x004290d8;
    memset(blocks, 0, sizeof(*blocks) * LEVEL_CELLS);
    int count = 0;
    for (int row = 0; row < LEVEL_ROWS; ++row) {
        for (int col = 0; col < LEVEL_COLS; ++col) {
            int i = row * LEVEL_COLS + col;
            int type = draft.cells[i];
            Block130OriginalBlock *block = blocks + i;
            block->state = type < 0 ? 1 : 2;
            block->type = type < 0 ? 9999 : type;
            if (type < 0) continue;
            if (solid(type) && type != 5) ++count;
            for (int f = 0; f < 32; ++f) {
                block->fragment_active[f] = 1;
                block->fragment_x[f] = 18.0 + col * 32.0 + (f % 8) * 4.0;
                block->fragment_y[f] = 18.0 + row * 16.0 + (f / 8) * 4.0;
            }
            if (!solid(type)) continue;
            if (col == 0) block->collision_mask |= 1;
            else if (solid(draft.cells[i - 1])) {
                block->collision_mask |= 1;
                blocks[i - 1].collision_mask |= 4;
            }
            if (col == LEVEL_COLS - 1) block->collision_mask |= 4;
            if (row == 0) block->collision_mask |= 2;
            else if (solid(draft.cells[i - LEVEL_COLS])) {
                block->collision_mask |= 2;
                blocks[i - LEVEL_COLS].collision_mask |= 8;
            }
        }
    }
    GI(0x0041d478) = count;
    GI(0x004b8da8) = GI(0x004b8e50) = 1;
    GI(0x004baf24) = 0;
    GI(0x00421308) = 1;
    GI(0x00428f60) = (int)GetTickCount();
    reset_input();
    editing = 0; trial = 1; name_focus = 0;
    ((int (WINAPI *)(unsigned int, int))0x0040de80)(5, 1);
}

static int valid_name(const char *name)
{
    size_t length = strlen(name);
    if (!length || length > 24) return 0;
    for (size_t i = 0; i < length; ++i) {
        char c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0;
    }
    if (!_stricmp(name,"CON") || !_stricmp(name,"PRN") ||
        !_stricmp(name,"AUX") || !_stricmp(name,"NUL")) return 0;
    if (length == 4 && (!_strnicmp(name,"COM",3) || !_strnicmp(name,"LPT",3)) &&
        name[3] >= '1' && name[3] <= '9') return 0;
    return 1;
}

static int level_path(char *path, const char *name)
{
    if (!valid_name(name) || strlen(custom_directory) + strlen(name) + 5 >= MAX_PATH) {
        strcpy_s(notice, sizeof(notice), "FAIL: INVALID NAME");
        return 0;
    }
    sprintf_s(path, MAX_PATH, "%s\\%s.txt", custom_directory, name);
    return 1;
}

static void save_level(void)
{
    char path[MAX_PATH], temporary[MAX_PATH];
    if (!level_path(path, level_name) || !level_validate(&draft, notice, sizeof(notice))) return;
    if (!GetTempFileNameA(custom_directory, "B13", 0, temporary)) {
        strcpy_s(notice, sizeof(notice), "FAIL: SAVE"); return;
    }
    FILE *stream = NULL;
    int ok = fopen_s(&stream, temporary, "wb") == 0;
    if (ok) {
        ok = level_write(stream, &draft, notice, sizeof(notice));
        if (fclose(stream) != 0) ok = 0;
    }
    if (ok) ok = MoveFileExA(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFileA(temporary);
    strcpy_s(notice, sizeof(notice), ok ? "SAVED" : "FAIL: SAVE");
}

static int compare_names(const void *a, const void *b) { return _stricmp(a, b); }

static void open_files(void)
{
    free(files); files = NULL; file_count = file_page = 0;
    char pattern[MAX_PATH];
    sprintf_s(pattern, MAX_PATH, "%s\\*.txt", custom_directory);
    WIN32_FIND_DATAA data;
    HANDLE find = FindFirstFileA(pattern, &data);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            char *dot = strrchr(data.cFileName, '.');
            if (!dot || _stricmp(dot, ".txt")) continue;
            *dot = 0;
            if (!valid_name(data.cFileName)) continue;
            void *grown = realloc(files, (file_count + 1) * sizeof(*files));
            if (!grown) { strcpy_s(notice, sizeof(notice), "FAIL: LOAD"); break; }
            files = grown;
            strcpy_s(files[file_count++], sizeof(*files), data.cFileName);
        } while (FindNextFileA(find, &data));
        FindClose(find);
    }
    if (file_count) qsort(files, file_count, sizeof(*files), compare_names);
    browsing = 1; name_focus = 0;
}

static void load_level(size_t index)
{
    char path[MAX_PATH];
    if (index >= file_count || !level_path(path, files[index])) return;
    FILE *stream = NULL;
    if (fopen_s(&stream, path, "rb") != 0) { strcpy_s(notice,sizeof(notice),"FAIL: LOAD"); return; }
    int ok = level_read(stream, &draft, notice, sizeof(notice));
    fclose(stream);
    if (ok) {
        strcpy_s(level_name, sizeof(level_name), files[index]);
        strcpy_s(notice, sizeof(notice), "LOADED");
    }
    browsing = 0;
}

static void new_level(void)
{
    for (int i = 0; i < LEVEL_CELLS; ++i) draft.cells[i] = -1;
    strcpy_s(level_name, sizeof(level_name), "untitled");
    notice[0] = 0;
    name_focus = 0;
}

static void leave_editor(void)
{
    finish_trial("");
    stop_audio();
    editing = browsing = name_focus = 0;
    reset_input();
    for (int i = 0; i < 8; ++i) ((GameDialog)0x0040b220)(i);
    GI(0x00421308) = 0x40;
    GI(0x004baf20) = GI(0x004baf24) = 0;
    GI(0x00428f60) = (int)GetTickCount();
}

void editor_open(void)
{
    if (!initialized) { new_level(); initialized = 1; }
    DWORD attributes = GetFileAttributesA(custom_directory);
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
        strcpy_s(notice,sizeof(notice),"FAIL: CUSTOM FOLDER");
    stop_audio();
    editing = 1; browsing = name_focus = 0;
    reset_input();
    GI(0x00421308) = 0x200;
}

static void draw_browser(POINT cursor, int pressed)
{
    fill(32,48,448,368,0); fill(34,50,444,364,255);
    centered(256,64,"LOAD LEVEL",2);
    if (!file_count) centered(256,112,"NO LEVELS",0);
    for (size_t i = 0; i < 11 && file_page + i < file_count; ++i) {
        int y = 96 + (int)i * 24;
        int hover = hit(cursor,48,y,416,20);
        text(48,y,files[file_page + i],hover);
        if (pressed && hover) { load_level(file_page + i); return; }
    }
    const char *labels[] = {"PREV", "NEXT", "CANCEL"};
    for (int i = 0; i < 3; ++i) {
        int x = 48 + i * 136;
        int hover = hit(cursor,x,376,120,24);
        text(x,376,labels[i],hover);
        if (pressed && hover) {
            if (i == 0 && file_page >= 11) file_page -= 11;
            if (i == 1 && file_page + 11 < file_count) file_page += 11;
            if (i == 2) browsing = 0;
        }
    }
}

static void draw_editor(void)
{
    ((GameVoid)0x004025a0)();
    POINT cursor = {-1,-1};
    (*(GameCursor *)0x00419114)(&cursor);
    int pressed = left_down && !was_down;
    was_down = left_down;
    if (browsing) wait_for_release = 1;
    else if (!left_down && !right_down) wait_for_release = 0;
    fill(0,0,640,480,255);
    centered(256,0,"LEVEL EDITOR",2);
    for (int x = 0; x <= LEVEL_COLS; ++x) fill(16+x*32,16,1,417,3);
    for (int y = 0; y <= LEVEL_ROWS; ++y) fill(16,16+y*16,481,1,3);
    if (!browsing && !wait_for_release && hit(cursor,16,16,480,416) && (left_down || right_down)) {
        int col = (cursor.x - 16) / 32, row = (cursor.y - 16) / 16;
        draft.cells[row * LEVEL_COLS + col] = right_down ? -1 : brush;
        notice[0] = 0; name_focus = 0;
    }
    for (int i = 0; i < LEVEL_CELLS; ++i) {
        if (draft.cells[i] >= 0)
            block_sprite(16+(i%LEVEL_COLS)*32,16+(i/LEVEL_COLS)*16,draft.cells[i]);
    }
    centered(568,8,"BLOCKS",2);
    for (int i = 0; i < 14; ++i) {
        int x = 520 + (i%2)*56, y = 40+(i/2)*28;
        int type = i == 13 ? -1 : types[i];
        if (brush == type) { fill(x-3,y-3,38,22,0); fill(x-2,y-2,36,20,255); }
        if (i == 13) text(x,y,"X",0); else block_sprite(x,y,type);
        if (!browsing && pressed && hit(cursor,x-4,y-4,44,24)) { brush = type; name_focus=0; }
    }
    const char *labels[] = {"NEW", "LOAD", "SAVE", "TEST", "BACK"};
    for (int i = 0; i < 5; ++i) {
        int y = 256 + i*32;
        int hover = !browsing && hit(cursor,512,y,120,24);
        centered(568,y,labels[i],hover);
        if (pressed && hover) {
            name_focus = 0;
            if (i == 0) new_level();
            if (i == 1) open_files();
            if (i == 2) save_level();
            if (i == 3) start_trial();
            if (i == 4) leave_editor();
        }
    }
    if (!browsing && pressed && hit(cursor,16,440,480,18)) { name_focus=replace_name=1; }
    char label[64];
    sprintf_s(label,sizeof(label),"NAME: %s%s",level_name,name_focus ? "_" : "");
    text(16,440,label,name_focus);
    text(16,460,notice[0] ? notice : "LEFT: DRAW   RIGHT: ERASE   F5: TEST",0);
    if (browsing) draw_browser(cursor,pressed);
    cursor_sprite(cursor);
}

static int __cdecl frame(void)
{
    if (!editing) {
        int result = ((GameFrame)0x00407fa0)();
        if (trial && (GI(0x00421308)==4 || GI(0x00421308)==8))
            finish_trial(GI(0x00421308)==4 ? "CLEAR" : "TRY AGAIN");
        return result;
    }
    DWORD now = GetTickCount();
    int index = GI(0x0041ce50);
    ((DWORD *)0x0049f6ac)[index] = now - (DWORD)GI(0x00428f60);
    GI(0x00428f60) = (int)now;
    GI(0x0041ce50) = (index + 1) % 2000;
    draw_editor();
    IDirectDrawSurface_Flip(*(LPDIRECTDRAWSURFACE *)0x004baf34, NULL, DDFLIP_WAIT);
    return 1;
}

static void __cdecl draw_trial(void)
{
    ((GameVoid)0x00406c00)();
    if (trial) {
        fill(510,424,130,56,255);
        centered(574,432,"ESC: EDIT",0);
        centered(574,456,"TEST",2);
    }
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_CLOSE || message == WM_DESTROY) finish_trial("");
    if (message == WM_KILLFOCUS) { reset_input(); navigation_keys = 0; }
    unsigned int key = wparam == VK_ESCAPE ? 1u : wparam == VK_F5 ? 2u : 0u;
    if (key && message == WM_KEYUP) navigation_keys &= ~key;
    if (key && message == WM_KEYDOWN) {
        if (navigation_keys & key) return 0;
        if (editing || trial) navigation_keys |= key;
    }
    if (trial && message == WM_KEYDOWN) {
        if (wparam == VK_ESCAPE || wparam == VK_F5) finish_trial("");
        return 0;
    }
    if (editing) {
        if (message == WM_LBUTTONDOWN) { left_down=1; return 0; }
        if (message == WM_LBUTTONUP) { left_down=0; return 0; }
        if (message == WM_RBUTTONDOWN) { right_down=1; return 0; }
        if (message == WM_RBUTTONUP) { right_down=0; return 0; }
        if (message == WM_MOUSEMOVE) return 0;
        if (message == WM_KEYDOWN) {
            if (wparam == VK_ESCAPE) { if (browsing) browsing=0; else leave_editor(); }
            else if (wparam == VK_F5 && !browsing) start_trial();
            else if (wparam == VK_RETURN) name_focus=0;
            return 0;
        }
        if (message == WM_CHAR) {
            if (name_focus) {
                size_t length = strlen(level_name);
                if (wparam == VK_BACK) {
                    if (replace_name) level_name[0]=0;
                    else if (length) level_name[length-1]=0;
                    replace_name=0;
                } else if ((wparam >= 'a' && wparam <= 'z') || (wparam >= 'A' && wparam <= 'Z') ||
                           (wparam >= '0' && wparam <= '9') || wparam=='_' || wparam=='-') {
                    if (replace_name) { length=0; replace_name=0; }
                    if (length < 24) { level_name[length]=(char)wparam; level_name[length+1]=0; }
                }
            }
            return 0;
        }
    }
    return CallWindowProcA(previous_proc, window, message, wparam, lparam);
}

static BOOL hook_call(uintptr_t address, uintptr_t expected, uintptr_t target)
{
    BYTE *site = (BYTE *)address;
    int32_t distance;
    memcpy(&distance,site+1,4);
    if (site[0]!=0xe8 || address+5+distance!=expected) return FALSE;
    DWORD protection, unused;
    if (!VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&protection)) return FALSE;
    distance=(int32_t)(target-address-5);
    memcpy(site+1,&distance,4);
    BOOL ok=VirtualProtect(site,5,protection,&unused);
    return FlushInstructionCache(GetCurrentProcess(),site,5) && ok;
}

BOOL editor_install(const char *directory)
{
    if (strlen(directory)+8 >= MAX_PATH) return FALSE;
    sprintf_s(custom_directory,MAX_PATH,"%scustom",directory);
    CreateDirectoryA(custom_directory,NULL);
    if (!hook_call(0x0040900a,0x00407fa0,(uintptr_t)frame)) return FALSE;
    static const uintptr_t draw_calls[] = {0x004081a6,0x0040821d,0x00408261,0x004082b1};
    for (int i=0;i<4;++i)
        if (!hook_call(draw_calls[i],0x00406c00,(uintptr_t)draw_trial)) return FALSE;
    SetLastError(0);
    previous_proc=(WNDPROC)SetWindowLongPtrA(*(HWND *)0x0049d29c,GWLP_WNDPROC,(LONG_PTR)window_proc);
    return previous_proc != NULL || GetLastError()==0;
}
