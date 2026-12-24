#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <ddraw.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "editor.h"
#include "audio_controls.h"
#include "level_file.h"
#include "original_layout.h"
#include "ui.h"

#define GI(a) (*(int *)(a))
typedef void (__cdecl *GameVoid)(void);
typedef int (__cdecl *GameFrame)(void);
typedef void (__cdecl *GameDialog)(int);
typedef void (__cdecl *GameText)(int, int, const char *, int);
typedef int (__cdecl *GameWidth)(const char *);
typedef int (WINAPI *GameStop)(unsigned int);
typedef BOOL (WINAPI *GameCursor)(LPPOINT);
typedef BOOL (WINAPI *GameSetCursor)(int, int);

static const int types[] = {0,1,2,5,6,7,9,10,12,13,14,15,16};
static Level draft;
static int initialized, editing, trial, brush, brush_index;
static int brush_variants[13];
static int left_down, right_down, was_down, name_focus, replace_name;
static char level_name[25] = "untitled";
static char notice[64];
static char custom_directory[MAX_PATH];
static WNDPROC previous_proc;
static int unfocused, move_seen, limit_moves;
static char (*files)[25];
static size_t file_count, file_page;
/* The stage page lists custom files and the built-in stages; the editor is entered from it. */
static int listing, tab, loaded;
static int list_selected, preview_ready;
static int builtin_stages[50], builtin_count;
static Level preview;
/* One undo step per stroke; the oldest is dropped when the list is full. */
static Level undo_steps[100];
static int undo_count, stroke, stroke_saved, last_col, last_row;
/* The file this stage came from or was last saved to: saving over any other file asks first. */
static char origin_name[25];
static int leave_after_save;
static int wait_for_release;
static unsigned int navigation_keys;
enum { MODAL_NONE, MODAL_ERROR, MODAL_PAUSE, MODAL_SAVED, MODAL_EXIT, MODAL_DELETE, MODAL_UNSAVED, MODAL_RESUME, MODAL_OVERWRITE };
static int dirty;
static const char *action_title="SAVE";
static int modal, title_was_down, right_return;
static char error_title[24], error_lines[2][40];
static POINT pause_cursor;
typedef char NativeDialogSizeCheck[sizeof(NativeDialog)==0x38 ? 1 : -1];
static PanelAnimation modal_animation;

static void begin_panel(PanelAnimation *animation)
{
    NativeDialog *slot=(NativeDialog *)0x004b8d28, saved_dialog=*slot;
    ((GameDialog)0x0040b220)(0);
    animation->dialog=*slot;
    *slot=saved_dialog;
    animation->phase=0;
}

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

/* Half-size brick for the stage page preview. */
static void small_block(int x, int y, int type)
{
    LPDIRECTDRAWSURFACE back=*(LPDIRECTDRAWSURFACE *)0x004baf38, atlas=*(LPDIRECTDRAWSURFACE *)0x004baf3c;
    RECT source = {type * 32, 176, type * 32 + 32, 192}, target = {x, y, x + 16, y + 8};
    if (type == 6 || type == 9) {
        RECT icon = {type == 6 ? 16 : 144, 144, type == 6 ? 32 : 160, 160}, spot = {x + 4, y, x + 12, y + 8};
        IDirectDrawSurface_Blt(back, &spot, atlas, &icon, DDBLT_KEYSRC | DDBLT_WAIT, NULL);
    }
    IDirectDrawSurface_Blt(back, &target, atlas, &source, DDBLT_KEYSRC | DDBLT_WAIT, NULL);
}

static int animated_panel(PanelAnimation *animation,int x,int y,int width,int height)
{
    NativeDialog *slot=(NativeDialog *)0x004b8d28, saved_dialog=*slot;
    NativeDialog *dialog=&animation->dialog;
    dialog->x=(x-8)/8; dialog->y=(y-8)/16;
    dialog->width=(width+16)/8; dialog->height=(height+16)/16;
    dialog->state=animation->phase==2 ? 4 : 2;
    *slot=*dialog;
    ((GameDialog)0x0040a970)(0);
    int done=((int (__cdecl *)(int))(animation->phase==2 ? 0x0040b160 : 0x0040b060))(0);
    *dialog=*slot;
    *slot=saved_dialog;
    if (done) animation->phase=animation->phase==2 ? 3 : 1;
    return animation->phase==1;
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

void ui_text(int x,int y,const char *value,int style) { text(x,y,value,style); }
void ui_centered(int x,int y,const char *value,int style) { centered(x,y,value,style); }
void ui_fill(int x,int y,int width,int height,DWORD color) { fill(x,y,width,height,color); }
int ui_hit(POINT p,int x,int y,int width,int height) { return hit(p,x,y,width,height); }
void ui_cursor(POINT point) { cursor_sprite(point); }
void ui_begin_panel(PanelAnimation *animation) { begin_panel(animation); }
int ui_panel(PanelAnimation *animation,int x,int y,int width,int height) { return animated_panel(animation,x,y,width,height); }

static void stop_audio(void)
{
    for (unsigned int i = 0; i < 20; ++i) ((GameStop)0x0040df10)(i);
}

static void sound(unsigned int slot, int loop)
{
    ((GameStop)0x0040df10)(slot);
    ((int (WINAPI *)(unsigned int, int))0x0040de80)(slot, loop);
}

void ui_sound(unsigned int slot,int loop) { sound(slot,loop); }
int input_limit_moves(void) { return limit_moves; }
void input_set_limit_moves(int enabled) { limit_moves=enabled; }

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
    trial = 0; editing = 1; modal = MODAL_NONE;
    reset_input();
    strcpy_s(notice, sizeof(notice), message);
}

static int solid(int type) { return type >= 0 && (type < 12 || type > 15); }

static void start_trial(void)
{
    action_title = listing ? "PLAY" : "TEST";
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
    GI(0x00421308) = 2;
    GI(0x004baf20) = GI(0x00428f70) = 0;
    GI(0x00428f60) = (int)GetTickCount();
    reset_input();
    editing = 0; trial = 1; name_focus = 0;
    sound(14, 0);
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

static void write_level(void)
{
    char path[MAX_PATH], temporary[MAX_PATH];
    action_title = "SAVE";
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
    if (ok) { dirty = 0; loaded = 1; strcpy_s(origin_name, sizeof(origin_name), level_name); }
}

static void show_stages(void);

/* After a save that was asked for on the way out, go on to the stage page. */
static void finish_save(void)
{
    if (!leave_after_save) return;
    leave_after_save=0;
    if (strcmp(notice,"SAVED")) return;
    notice[0]=0; sound(13,0); show_stages();
}

static void save_level(int leave)
{
    char path[MAX_PATH];
    leave_after_save=leave;
    action_title = "SAVE";
    if (level_path(path, level_name) && level_validate(&draft, notice, sizeof(notice)) &&
        _stricmp(level_name, origin_name) && GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
        modal=MODAL_OVERWRITE; begin_panel(&modal_animation); reset_input(); sound(12,0);
        return;
    }
    write_level();
    finish_save();
}

static int compare_names(const void *a, const void *b) { return _stricmp(a, b); }

static void scan_files(void)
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
            if (!grown) break;
            files = grown;
            strcpy_s(files[file_count++], sizeof(*files), data.cFileName);
        } while (FindNextFileA(find, &data));
        FindClose(find);
    }
    if (file_count) qsort(files, file_count, sizeof(*files), compare_names);
}

/* Leaves the reason in notice when the file cannot be used. */
static int read_level(const char *name, Level *out)
{
    char path[MAX_PATH];
    FILE *stream = NULL;
    if (!level_path(path, name)) return 0;
    if (fopen_s(&stream, path, "rb") != 0) { strcpy_s(notice,sizeof(notice),"FAIL: LOAD"); return 0; }
    int ok = level_read(stream, out, notice, sizeof(notice));
    fclose(stream);
    return ok;
}

/* Runs the original loader for one stage and reads the grid back from the play field. */
static void builtin_level(int stage, Level *out)
{
    int times[50], kept_stage=GI(0x00425268), count=GI(0x0041d478);
    memcpy(times,(void *)0x004251a0,sizeof(times));
    GI(0x00425268)=stage;
    ((GameVoid)0x004012d0)();
    const Block130OriginalBlock *blocks=(const Block130OriginalBlock *)0x004290d8;
    for (int i=0;i<LEVEL_CELLS;++i) out->cells[i]=blocks[i].state==2 ? blocks[i].type : -1;
    memcpy((void *)0x004251a0,times,sizeof(times));
    GI(0x00425268)=kept_stage; GI(0x0041d478)=count;
}

/* Built-in stages follow FREE MODE: all of them once it is open, before that only the cleared ones. */
static void scan_builtin(void)
{
    builtin_count=0;
    for (int stage=0;stage<50;++stage) {
        int best=GI(0x0041d488+stage*0x140); /* first place; 5999999 until someone clears the stage */
        if (GI(0x0041ce54)==1 || (best>0 && best<5999999)) builtin_stages[builtin_count++]=stage;
    }
}

static size_t list_count(void) { return tab ? (size_t)builtin_count : file_count; }

static void select_stage(int index)
{
    list_selected=index; preview_ready=0;
    if (index<0 || (size_t)index>=list_count()) { list_selected=-1; return; }
    if (tab) { builtin_level(builtin_stages[index],&preview); preview_ready=1; }
    else { preview_ready=read_level(files[index],&preview); notice[0]=0; } /* a bad file just shows empty */
}

static void empty_level(Level *level)
{
    for (int i = 0; i < LEVEL_CELLS; ++i) level->cells[i] = -1;
}

static void new_level(void)
{
    empty_level(&draft);
    strcpy_s(level_name, sizeof(level_name), "untitled");
    notice[0] = 0;
    name_focus = 0;
    dirty = loaded = 0;
    undo_count = stroke = 0; origin_name[0] = 0;
}

/* Leaving drops the whole editing session: the stage, its name, the selected
   brick and variants, the file list and any pending notice. */
static void leave_editor(void)
{
    finish_trial("");
    stop_audio();
    editing = listing = name_focus = modal = 0;
    new_level();
    memcpy(brush_variants,types,sizeof(types));
    brush = brush_index = replace_name = 0;
    free(files); files = NULL; file_count = file_page = 0;
    list_selected = -1; preview_ready = 0;
    reset_input();
    for (int i = 0; i < 8; ++i) ((GameDialog)0x0040b220)(i);
    GI(0x00421308) = 0x40;
    GI(0x004baf20) = GI(0x004baf24) = 0;
    GI(0x00428f60) = (int)GetTickCount();
}

void editor_open(void)
{
    if (!initialized) { memcpy(brush_variants,types,sizeof(types)); new_level(); initialized = 1; }
    DWORD attributes = GetFileAttributesA(custom_directory);
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
        strcpy_s(notice,sizeof(notice),"FAIL: CUSTOM FOLDER");
    stop_audio();
    editing = listing = 1; tab = name_focus = modal = 0;
    scan_files(); select_stage(-1);
    for (int i=0;i<8;++i) ((GameDialog)0x0040b220)(i);
    reset_input();
    GI(0x00421308) = 0x200;
    sound(12, 0);
}

static void describe_notice(int failed)
{
    if (!failed) {
        strcpy_s(error_title,sizeof(error_title),"STAGE SAVED");
        sprintf_s(error_lines[0],sizeof(error_lines[0]),"%s.txt",level_name);
        strcpy_s(error_lines[1],sizeof(error_lines[1]),"SAVED IN THE CUSTOM FOLDER");
        return;
    }
    static const struct { const char *code, *first, *second; } reasons[] = {
        {"ADD BREAKABLE BLOCK","NO BREAKABLE BLOCK YET","ADD AT LEAST ONE AND TRY AGAIN"},
        {"INVALID NAME","THE NAME CANNOT BE USED","USE LETTERS DIGITS _ AND -"},
        {"INVALID FORMAT","THIS IS NOT A VALID STAGE FILE","TRY ANOTHER FILE"},
        {"INVALID BLOCK","THIS IS NOT A VALID STAGE FILE","TRY ANOTHER FILE"},
        {"CUSTOM FOLDER","THE CUSTOM FOLDER IS MISSING","CREATE IT NEXT TO THE GAME"},
        {"SAVE","THE FILE COULD NOT BE WRITTEN","CHECK THE CUSTOM FOLDER"},
        {"LOAD","THE FILE COULD NOT BE READ","CHECK THE CUSTOM FOLDER"},
        {"READ","THE FILE COULD NOT BE READ","CHECK THE CUSTOM FOLDER"},
        {"WRITE","THE FILE COULD NOT BE WRITTEN","CHECK THE CUSTOM FOLDER"},
    };
    sprintf_s(error_title,sizeof(error_title),"%s FAILED",action_title);
    error_lines[0][0]=error_lines[1][0]=0;
    for (size_t i=0;i<sizeof(reasons)/sizeof(*reasons);++i)
        if (!strcmp(notice+6,reasons[i].code)) {
            strcpy_s(error_lines[0],sizeof(error_lines[0]),reasons[i].first);
            strcpy_s(error_lines[1],sizeof(error_lines[1]),reasons[i].second);
            return;
        }
    strcpy_s(error_lines[0],sizeof(error_lines[0]),notice+6);
}

static void show_notice(void)
{
    int failed=strncmp(notice,"FAIL:",5)==0;
    if (!failed && strcmp(notice,"SAVED")) return;
    describe_notice(failed);
    notice[0]=0; modal=failed ? MODAL_ERROR : MODAL_SAVED; name_focus=0;
    begin_panel(&modal_animation);
    reset_input(); wait_for_release=1;
    sound(failed ? 10u : 12u,0);
}

static void pause_trial(void)
{
    (*(GameCursor *)0x00419114)(&pause_cursor);
    ((GameStop)0x0040df10)(5); ((GameStop)0x0040df10)(18);
    sound(12,0); modal=MODAL_PAUSE; reset_input();
    begin_panel(&modal_animation);
}

static void complete_modal(void)
{
    int paused=modal==MODAL_PAUSE;
    modal=MODAL_NONE; reset_input(); wait_for_release=1;
    if (paused) (*(GameSetCursor *)0x00419110)(pause_cursor.x,pause_cursor.y);
    if (paused && GI(0x00421308)==1) sound(GI(0x004b8fcc)>0 ? 18u : 5u,1);
    GI(0x00428f60)=(int)GetTickCount();
}

static void dismiss_modal(void)
{
    if (modal==MODAL_PAUSE && audio_volume_open()) { audio_volume_close(); reset_input(); return; }
    if (modal_animation.phase==2) return;
    if (modal==MODAL_RESUME) GI(0x004b8e88)=2;
    modal_animation.phase=2;
    reset_input(); sound(13,0);
}


/* One unfinished time-trial run, kept in its own file beside the game. Every write ignores errors,
   like the original record saving. */
typedef struct {
    char magic[8];
    int version, valid;
    char name[8];
    int name_length, stage, total_ms, stage_ms, times[50], places[50], rank;
} RunSave;
static char run_path[MAX_PATH];
static RunSave run;
static int run_previous;

static void run_write(const RunSave *value)
{
    HANDLE file=CreateFileA(run_path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    DWORD written;
    if (file==INVALID_HANDLE_VALUE) return;
    WriteFile(file,value,sizeof(*value),&written,NULL);
    CloseHandle(file);
}

static int run_read(RunSave *value)
{
    HANDLE file=CreateFileA(run_path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    DWORD count=0;
    int ok=0;
    if (file==INVALID_HANDLE_VALUE) return 0;
    ok=ReadFile(file,value,sizeof(*value),&count,NULL) && count==sizeof(*value);
    CloseHandle(file);
    return ok && !memcmp(value->magic,"B130RUN",8) && value->version==1 && value->valid==1 &&
           value->stage>=0 && value->stage<50 && value->name_length>=0 && value->name_length<=7 &&
           value->total_ms>=0 && value->stage_ms>=0 && value->name[7]==0;
}

void run_forget(void) { RunSave none={0}; run_write(&none); }

/* A cleared stage is saved as the next one, which is where the run would go on. */
static void run_save(void)
{
    int state=GI(0x00421308), stage=GI(0x00425268);
    RunSave value={"B130RUN",1,1};
    memcpy(value.name,(const void *)0x00428f68,8); value.name[7]=0;
    value.name_length=GI(0x0041d480); value.total_ms=GI(0x0041d47c);
    memcpy(value.times,(const void *)0x004251a0,sizeof(value.times));
    memcpy(value.places,(const void *)0x004b8ef4,sizeof(value.places));
    value.rank=GI(0x0049d298);
    if (state==4 && stage<49) { stage++; value.times[stage]=0; }
    value.stage=stage; value.stage_ms=value.times[stage];
    run_write(&value);
}

static int run_in_progress(void)
{
    int state=GI(0x00421308);
    return !editing && !trial && GI(0x0049d284)==1 && (state&15)!=0;
}

void run_leave_save(void)
{
    if (run_in_progress()) run_save();
}

/* Called after every normal frame: a stage entry is a checkpoint, the ending closes the run. */
static void run_watch(void)
{
    int state=GI(0x00421308);
    if (!editing && !trial && GI(0x0049d284)==1) {
        if (state==2 && run_previous!=2) run_save();
        if (state==0x10 && run_previous!=0x10) { RunSave none={0}; run_write(&none); }
    }
    run_previous=state;
}

static void run_resume(void)
{
    memcpy((void *)0x00428f68,run.name,8);
    GI(0x0041d480)=run.name_length; GI(0x0049d284)=1; GI(0x00425268)=run.stage;
    memcpy((void *)0x004b8ef4,run.places,sizeof(run.places)); GI(0x0049d298)=run.rank;
    ((GameStop)0x0040df10)(17); ((GameStop)0x0040df10)(14); sound(14,0);
    ((GameVoid)0x004012d0)();
    /* The stage starts over, but the clock goes on from where the run was left. */
    ((int *)0x004251a0)[run.stage]=run.stage_ms; GI(0x0041d47c)=run.total_ms;
    GI(0x004baf20)=0; GI(0x00428f70)=0; GI(0x00421308)=2;
}

/* Time trial was chosen on the mode dialog: offer the saved run before the name is asked. */
static int title_phase=1, title_timer;

static void run_offer(void)
{
    ((GameDialog)0x0040b220)(6);
    /* Put the title back as it was when TIME TRIAL was clicked, so it is not set up (and heard) again. */
    GI(0x00421308)=0x40; GI(0x004290d0)=0;
    GI(0x004baf20)=title_phase; GI(0x004baf24)=title_timer;
    modal=MODAL_RESUME;
    begin_panel(&modal_animation); reset_input();
    sound(12,0);
}

/* Back from the editor to the stage page, on the stage that was being edited when it has a file. */
static void show_stages(void)
{
    listing=1; tab=0; name_focus=0;
    scan_files(); select_stage(-1);
    for (size_t i=0;i<file_count;++i)
        if (!_stricmp(files[i],level_name)) { file_page=i/11*11; select_stage((int)i); }
    reset_input(); wait_for_release=1;
}

static int draft_empty(void)
{
    for (int i=0;i<LEVEL_CELLS;++i) if (draft.cells[i]>=0) return 0;
    return 1;
}

/* Leaving only asks when there is something to lose: a new stage with nothing on it is not. */
static void request_leave(void)
{
    if (!dirty || (!loaded && draft_empty())) { sound(13,0); show_stages(); return; }
    modal=MODAL_UNSAVED;
    begin_panel(&modal_animation); reset_input();
    sound(12,0);
}

static void show_error(const char *title,const char *first,const char *second)
{
    strcpy_s(error_title,sizeof(error_title),title);
    strcpy_s(error_lines[0],sizeof(error_lines[0]),first);
    strcpy_s(error_lines[1],sizeof(error_lines[1]),second);
    modal=MODAL_ERROR; begin_panel(&modal_animation);
    reset_input(); wait_for_release=1; sound(10,0);
}

static void edit_stage(void)
{
    listing=0; name_focus=0; notice[0]=0;
    reset_input(); wait_for_release=1; sound(12,0);
}

static void stage_action(int action)
{
    int chosen=list_selected>=0;
    if (action==3) { new_level(); edit_stage(); return; }
    if (action==4) { leave_editor(); return; }
    if (!chosen) return;
    if (action==0) { /* PLAY */
        action_title="PLAY";
        if (tab) draft=preview;
        else if (!read_level(files[list_selected],&draft)) return;
        start_trial();
    } else if (action==1 && tab) { /* a copy to edit; the built-in stage itself is never written */
        new_level(); draft=preview; dirty=1; edit_stage();
    } else if (action==1) {
        new_level(); action_title="LOAD";
        strcpy_s(level_name,sizeof(level_name),files[list_selected]);
        /* Content that cannot be read opens as an empty stage, after saying so. */
        if (!read_level(level_name,&draft)) empty_level(&draft);
        loaded=1; strcpy_s(origin_name,sizeof(origin_name),level_name);
        listing=0; reset_input(); wait_for_release=1;
        if (!notice[0]) sound(12,0);
    } else if (action==2 && !tab) {
        modal=MODAL_DELETE; begin_panel(&modal_animation); reset_input(); sound(12,0);
    }
}

static void delete_stage(void)
{
    char path[MAX_PATH];
    int index=list_selected;
    if (index>=0 && (size_t)index<file_count && level_path(path,files[index])) DeleteFileA(path);
    notice[0]=0;
    scan_files();
    if ((size_t)index>=file_count) index=(int)file_count-1;
    file_page=index>0 ? (size_t)index/11*11 : 0;
    select_stage(index);
}

static void open_exit(int from_key)
{
    modal=MODAL_EXIT;
    begin_panel(&modal_animation); reset_input();
    if (from_key) navigation_keys|=1u;
    sound(12,0);
}

static void draw_modal(POINT cursor, int pressed)
{
    int compact=modal==MODAL_EXIT || modal==MODAL_DELETE || modal==MODAL_OVERWRITE;
    int ready=modal==MODAL_PAUSE ? animated_panel(&modal_animation,136,152,368,240) :
        modal==MODAL_UNSAVED ? animated_panel(&modal_animation,176,136,288,224) :
        modal==MODAL_RESUME ? animated_panel(&modal_animation,128,120,384,272) :
        animated_panel(&modal_animation,compact ? 208 : 112,152,compact ? 224 : 416,176);
    if (modal_animation.phase==3) { complete_modal(); return; }
    if (!ready) return;
    if (modal==MODAL_EXIT) {
        centered(320,168,"EXIT GAME?",2);
        int yes=hit(cursor,216,248,208,16), cancel=hit(cursor,216,280,208,16);
        centered(320,248,"YES",yes); centered(320,280,"CANCEL",cancel);
        if (pressed && yes) {
            modal=MODAL_NONE;
            PostMessageA(*(HWND *)0x0049d29c,WM_CLOSE,0,0);
        }
        else if (pressed && cancel) dismiss_modal();
    } else if (modal==MODAL_DELETE) {
        centered(320,168,"DELETE STAGE?",2);
        if (list_selected>=0 && (size_t)list_selected<file_count) centered(320,204,files[list_selected],0);
        int yes=hit(cursor,216,248,208,16), cancel=hit(cursor,216,280,208,16);
        centered(320,248,"YES",yes); centered(320,280,"CANCEL",cancel);
        if (pressed && yes) { modal=MODAL_NONE; reset_input(); wait_for_release=1; sound(13,0); delete_stage(); }
        else if (pressed && cancel) dismiss_modal();
    } else if (modal==MODAL_OVERWRITE) {
        char line[40];
        centered(320,168,"OVERWRITE?",2);
        sprintf_s(line,sizeof(line),"%s.txt",level_name); centered(320,204,line,0);
        int yes=hit(cursor,216,248,208,16), cancel=hit(cursor,216,280,208,16);
        centered(320,248,"YES",yes); centered(320,280,"CANCEL",cancel);
        if (pressed && yes) {
            modal=MODAL_NONE; reset_input(); wait_for_release=1;
            write_level();
            if (leave_after_save && strcmp(notice,"SAVED")) leave_after_save=0;
            finish_save();
        }
        else if (pressed && cancel) { leave_after_save=0; dismiss_modal(); }
    } else if (modal==MODAL_RESUME) {
        char line[40];
        centered(320,136,"RESUME?",2);
        sprintf_s(line,sizeof(line),"NAME: %s",run.name); centered(320,176,line,0);
        sprintf_s(line,sizeof(line),"STAGE: %02d / 50",run.stage+1); centered(320,200,line,0);
        sprintf_s(line,sizeof(line),"TOTAL TIME: %02d:%02d.%02d",run.total_ms/60000,
                  run.total_ms%60000/1000,run.total_ms%1000/10);
        centered(320,224,line,0);
        sprintf_s(line,sizeof(line),"STAGE TIME: %02d:%02d.%02d",run.stage_ms/60000,
                  run.stage_ms%60000/1000,run.stage_ms%1000/10);
        centered(320,248,line,0);
        const char *labels[]={"CONTINUE","RESTART","CANCEL"};
        for (int i=0;i<3;++i) {
            int y=296+i*32, hover=hit(cursor,216,y,208,16);
            centered(320,y,labels[i],hover);
            if (!pressed || !hover) continue;
            if (i==2) { dismiss_modal(); return; }
            modal=MODAL_NONE;
            if (i==0) run_resume();
            else {
                RunSave none={0};
                run_write(&none);
                GI(0x004baf20)=0; GI(0x00421308)=0x80;
            }
            return;
        }
    } else if (modal==MODAL_UNSAVED) {
        centered(320,152,"UNSAVED CHANGES",2);
        centered(320,184,"SAVE BEFORE",0);
        centered(320,208,"LEAVING?",0);
        const char *labels[]={"SAVE","DISCARD","CANCEL"};
        for (int i=0;i<3;++i) {
            int y=256+i*32, hover=hit(cursor,216,y,208,16);
            centered(320,y,labels[i],hover);
            if (!pressed || !hover) continue;
            if (i==2) { dismiss_modal(); return; }
            modal=MODAL_NONE;
            if (i==0) { save_level(1); if (!modal) show_notice(); return; }
            sound(13,0); show_stages();
            return;
        }
    } else if (modal==MODAL_ERROR || modal==MODAL_SAVED) {
        centered(320,168,error_title,2);
        centered(320,208,error_lines[0],0);
        centered(320,232,error_lines[1],0);
        int hover=hit(cursor,144,288,352,16);
        centered(320,288,"OK",hover);
        if (pressed && hover) dismiss_modal();
    } else if (modal==MODAL_PAUSE) {
        int child=audio_volume_open();
        centered(320,168,"PAUSE",2);
        int adjust=!child && hit(cursor,144,224,352,16);
        centered(320,224,"ADJUST VOLUME",adjust);
        if (adjust && pressed) { audio_volume_show(); reset_input(); }
        const char *labels[]={"TRY AGAIN",listing ? "BACK TO STAGES" : "BACK TO EDITOR","CANCEL"};
        const int rows[]={272,304,352};
        for (int i=0;i<3;++i) {
            int y=rows[i], hover=!child && hit(cursor,144,y,352,16);
            centered(320,y,labels[i],hover);
            if (pressed && hover) {
                if (i==0) {
                    NativeDialog closing=modal_animation.dialog;
                    finish_trial(""); start_trial();
                    closing.state=4;
                    *(NativeDialog *)0x004b8d98=closing;
                    GI(0x004a1620)=pause_cursor.x; GI(0x004a1624)=pause_cursor.y;
                } else if (i==1) {
                    finish_trial(""); sound(14,0);
                } else dismiss_modal();
                return;
            }
        }
        if (child) audio_volume_draw(&cursor,left_down,pressed);
    }
}

static void draw_stages(POINT cursor, int pressed)
{
    static const char *const tabs[]={"CUSTOM","BUILT-IN"};
    char line[40];
    int action=-1;
    centered(320,0,"STAGES",2);
    for (int i=0;i<2;++i) {
        int x=104+i*144, hover=!modal && hit(cursor,x-64,28,128,24);
        if (tab==i) fill(x-56,50,112,2,0);
        centered(x,32,tabs[i],hover);
        if (!pressed || !hover || tab==i) continue;
        if (i==1) {
            scan_builtin();
            /* Nothing to list: stay on this tab and keep drawing it under the message. */
            if (!builtin_count) { show_error("BUILT-IN STAGES","You Must Clear All Stages First !!",""); continue; }
        }
        tab=i; file_page=0; select_stage(-1); sound(12,0);
    }
    size_t count=list_count(); /* after the tabs: a switch changes which list the rows below read */
    if (!count) text(40,72,"NO STAGES",0);
    for (size_t i=0;i<11 && file_page+i<count;++i) {
        int index=(int)(file_page+i), y=72+(int)i*24, hover=!modal && hit(cursor,32,y-2,280,20);
        if (index==list_selected) { fill(32,y-3,280,22,0); fill(33,y-2,278,20,255); }
        if (tab) sprintf_s(line,sizeof(line),"STAGE %02d",builtin_stages[index]+1);
        text(40,y,tab ? line : files[index],hover);
        if (pressed && hover && index!=list_selected) { select_stage(index); sound(12,0); }
    }
    int pages=count ? (int)((count+10)/11) : 1;
    int previous=!modal && hit(cursor,32,344,64,16), next=!modal && hit(cursor,248,344,64,16);
    text(40,344,"PREV",previous); text(256,344,"NEXT",next);
    sprintf_s(line,sizeof(line),"%d / %d",(int)(file_page/11)+1,pages); centered(172,344,line,0);
    if (pressed && previous && file_page>=11) { file_page-=11; sound(12,0); }
    if (pressed && next && file_page+11<count) { file_page+=11; sound(12,0); }

    fill(351,63,242,1,3); fill(351,272,242,1,3); fill(351,63,1,210,3); fill(592,63,1,210,3);
    if (list_selected>=0 && preview_ready)
        for (int i=0;i<LEVEL_CELLS;++i)
            if (preview.cells[i]>=0) small_block(352+(i%LEVEL_COLS)*16,64+(i/LEVEL_COLS)*8,preview.cells[i]);
    if (list_selected>=0) {
        if (tab) sprintf_s(line,sizeof(line),"STAGE %02d",builtin_stages[list_selected]+1);
        centered(472,280,tab ? line : files[list_selected],0);
    }
    const char *labels[]={"PLAY",tab ? "USE AS TEMPLATE" : "EDIT","DELETE","NEW","MAIN MENU"};
    static const int rows[]={312,340,368,396,436};
    for (int i=0;i<5;++i) {
        if (i==2 && tab) continue;
        int hover=!modal && hit(cursor,368,rows[i]-2,208,20);
        centered(472,rows[i],labels[i],hover);
        if (pressed && hover) action=i;
    }
    text(16,460,"ESC: MAIN MENU",0);
    if (action>=0) stage_action(action); /* once the page is drawn, so the frame is never half empty */
}

static int next_variant(int index)
{
    int type=brush_variants[index], base=types[index];
    if (base==2) return type==4 ? 2 : type+1;
    if (base==0 || base==7 || base==10 || base==16) return type==base ? base+1 : base;
    return type;
}

static void undo(void)
{
    if (!undo_count || stroke) return;
    draft = undo_steps[--undo_count];
    dirty = 1; notice[0] = 0;
    sound(13,0);
}

static void draw_editor(void)
{
    ((GameVoid)0x004025a0)();
    show_notice();
    POINT cursor = {-1,-1};
    (*(GameCursor *)0x00419114)(&cursor);
    int pressed = left_down && !was_down;
    was_down = left_down;
    if (modal) wait_for_release = 1;
    else if (!left_down && !right_down) wait_for_release = 0;
    fill(0,0,640,480,255);
    if (listing) {
        int open=modal;
        if (!modal && !wait_for_release) draw_stages(cursor,pressed); else draw_stages(cursor,0);
        show_notice();
        if (modal) draw_modal(cursor,pressed && open==modal);
        cursor_sprite(cursor);
        return;
    }
    centered(256,0,"LEVEL EDITOR",2);
    for (int x = 0; x <= LEVEL_COLS; ++x) fill(16+x*32,16,1,417,3);
    for (int y = 0; y <= LEVEL_ROWS; ++y) fill(16,16+y*16,481,1,3);
    if (!left_down && !right_down) stroke = 0;
    if (!modal && !wait_for_release && hit(cursor,16,16,480,416) && (left_down || right_down)) {
        int col = (cursor.x - 16) / 32, row = (cursor.y - 16) / 16;
        int placed = right_down ? -1 : brush;
        if (!stroke) { stroke = 1; stroke_saved = 0; last_col = col; last_row = row; }
        /* Fill every cell between the last frame's position and this one, so a fast drag leaves no gaps. */
        int steps = abs(col - last_col) > abs(row - last_row) ? abs(col - last_col) : abs(row - last_row);
        for (int step = 0; step <= steps; ++step) {
            int x = steps ? last_col + (col - last_col) * step / steps : col;
            int y = steps ? last_row + (row - last_row) * step / steps : row;
            int *cell = draft.cells + y * LEVEL_COLS + x;
            if (*cell == placed) continue;
            if (!stroke_saved) {
                if (undo_count == 100) memmove(undo_steps, undo_steps + 1, sizeof(undo_steps) - sizeof(*undo_steps));
                else ++undo_count;
                undo_steps[undo_count - 1] = draft; stroke_saved = 1;
            }
            *cell = placed; dirty = 1;
        }
        last_col = col; last_row = row;
        notice[0] = 0; name_focus = 0;
    } else stroke = 0;
    for (int i = 0; i < LEVEL_CELLS; ++i) {
        if (draft.cells[i] >= 0)
            block_sprite(16+(i%LEVEL_COLS)*32,16+(i/LEVEL_COLS)*16,draft.cells[i]);
    }
    centered(568,8,"BLOCKS",2);
    for (int i = 0; i < 14; ++i) {
        int x = 520 + (i%2)*56, y = 40+(i/2)*28;
        int type = i == 13 ? -1 : brush_variants[i];
        if (brush_index == i) { fill(x-3,y-3,38,22,0); fill(x-2,y-2,36,20,255); }
        if (i == 13) text(x,y,"X",0); else block_sprite(x,y,type);
        if (!modal && pressed && hit(cursor,x-4,y-4,44,24)) {
            if (brush_index==i && i<13) brush_variants[i]=next_variant(i);
            brush_index=i; brush=i==13 ? -1 : brush_variants[i]; name_focus=0;
        }
    }
    const char *labels[] = {"UNDO", "SAVE", "TEST", "STAGES"};
    for (int i = 0; i < 4; ++i) {
        int y = 288 + i*32;
        int hover = !modal && hit(cursor,504,y,128,24);
        centered(568,y,labels[i],hover);
        if (pressed && hover) {
            name_focus = 0;
            if (i == 0) undo();
            if (i == 1) save_level(0);
            if (i == 2) start_trial();
            if (i == 3) request_leave();
        }
    }
    if (!modal && pressed && hit(cursor,16,440,480,18)) { name_focus=replace_name=1; }
    char label[64];
    sprintf_s(label,sizeof(label),"NAME: %s%s",level_name,name_focus ? "_" : "");
    text(16,440,label,name_focus);
    text(16,460,"LEFT: DRAW  RIGHT: ERASE  CTRL+Z: UNDO  F5: TEST",0);
    if (strncmp(notice,"FAIL:",5) && strcmp(notice,"SAVED")) centered(568,432,notice,0);
    int old_modal=modal;
    show_notice();
    if (modal) draw_modal(cursor,pressed && old_modal==modal);
    cursor_sprite(cursor);
}

static int top_dialog(void)
{
    static const int order[]={7,1,3,4,0,6,2,5};
    int state=GI(0x00421308);
    for (int i=0;i<8;++i) {
        int id=order[i], gameplay=id==2 || id==5 || id==1;
        if ((gameplay ? (state&15)!=0 || (id==1 && state==0x40) : state==0x40) && GI(0x004b8d38+id*0x38)!=1)
            return id;
    }
    return -1;
}

static int close_original_menu(void)
{
    int id=top_dialog();
    if (id<0) return 0;
    if (id==0) { options_back(); GI(0x004290d0)=0; return 1; }
    if (GI(0x004b8d38+id*0x38)!=4) {
        sound(13,0);
        if ((id==2 || id==5) && GI(0x00421308)==1)
            sound(GI(0x004b8fcc)>0 ? 18u : 5u,1);
        GI(0x004b8d38+id*0x38)=4;
    }
    GI(0x004290d0)=0;
    return 1;
}

static void __cdecl draw_title_version(int x,int y,const char *value,int style)
{
    (void)x; (void)value;
    centered(320,y,"Version 1.30 remaster",style);
}

static void __cdecl draw_title(void)
{
    int down=GI(0x004290d0)!=0, pressed=down && !title_was_down;
    title_was_down=down;
    GI(0x004290d0)=0;
    ((GameVoid)0x00405a60)();
    GI(0x004290d0)=down;
    fill(0,224,640,168,255);
    POINT cursor={-1,-1};
    (*(GameCursor *)0x00419114)(&cursor);
    const char *labels[]={"GAME START","RANKING","LEVEL EDITOR","OPTIONS","EXIT GAME"};
    int interactive=top_dialog()<0 && !modal;
    for (int i=0;i<5;++i) {
        int y=232+i*32, hover=interactive && hit(cursor,176,y,288,24);
        centered(320,y,labels[i],hover);
        if (pressed && hover) {
            sound(12,0); GI(0x004290d0)=0;
            if (i==0) GI(0x004b8e88)=2;
            if (i==1) {
                ((GameStop)0x0040df10)(1);
                GI(0x00421308)=0x100; GI(0x004baf20)=0;
            }
            if (i==2) editor_open();
            if (i==3) GI(0x004b8d38)=2;
            if (i==4) open_exit(0);
        }
    }
    cursor_sprite(cursor);
}

static void __cdecl draw_trial(void);

static void __cdecl trial_clear(void);

/* Like the original frame, keep the READY, clear and game-over animations behind the pause. */
static void draw_result_animation(DWORD elapsed)
{
    int state=GI(0x00421308);
    if (state==4) {
        GI(0x004baf24)+=(int)elapsed;
        if (GI(0x004baf24)>0x32) { GI(0x004baf24)=0; GI(0x00428f70)=GI(0x00428f70)!=1; }
        trial_clear();
    } else if (state==8) ((GameVoid)0x00405770)();
    else if (state==2) ((GameVoid)0x00404af0)();
}

/* The original loop drains every queued message before it draws, and a mouse that reports
   thousands of moves a second can keep it there. One move per frame is enough: positions
   are read with GetCursorPos. [Input] LimitMouseMoves=0 in block130-modern.ini turns it off. */
static BOOL WINAPI peek_message(MSG *message,HWND window,UINT first,UINT last,UINT flags)
{
    typedef BOOL (WINAPI *Peek)(MSG *,HWND,UINT,UINT,UINT);
    Peek peek=*(Peek *)0x00419140;
    if (!limit_moves || !move_seen) {
        BOOL found=peek(message,window,first,last,flags);
        if (found && message->message==WM_MOUSEMOVE) move_seen=1;
        return found;
    }
    return peek(message,window,0,WM_MOUSEMOVE-1,flags) || peek(message,window,WM_MOUSEMOVE+1,0xffff,flags);
}

/* The renderer centres the window on the primary monitor; start on the one the player is using. */
static void place_on_active_monitor(void)
{
    HWND window=*(HWND *)0x0049d29c;
    POINT cursor; RECT frame; MONITORINFO active={sizeof active};
    if (!GetPhysicalCursorPos(&cursor) || !GetWindowRect(window,&frame)) return;
    if (!(GetWindowLongA(window,GWL_STYLE) & WS_CAPTION)) return; /* started in full screen */
    HMONITOR monitor=MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST);
    if (monitor==MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST) || !GetMonitorInfoA(monitor,&active)) return;
    int width=frame.right-frame.left, height=frame.bottom-frame.top;
    int x=active.rcWork.left+(active.rcWork.right-active.rcWork.left-width)/2;
    int y=active.rcWork.top+(active.rcWork.bottom-active.rcWork.top-height)/2;
    if (y<active.rcWork.top) y=active.rcWork.top;
    HDWP move=BeginDeferWindowPos(1); /* the renderer ignores a plain SetWindowPos on this window */
    if (move) move=DeferWindowPos(move,window,NULL,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    if (move) EndDeferWindowPos(move);
}

static int __cdecl frame(void)
{
    static int placed;
    static DWORD last_frame;
    if (!placed) { placed=1; place_on_active_monitor(); }
    move_seen=0;

    if (unfocused) { Sleep(10); return 1; }
    /* Time spent without focus, or held up by a window drag or resize, is not play time. */
    if (GetTickCount()-last_frame>200) GI(0x00428f60)=(int)GetTickCount();
    last_frame=GetTickCount();
    if (!editing && !trial && !modal && GI(0x00421308)==0x40) {
        title_phase=GI(0x004baf20); title_timer=GI(0x004baf24);
    }
    if (!editing && !trial && !modal && GI(0x00421308)==0x80 && GI(0x0049d284)==1 && run_read(&run))
        run_offer();
    if (!editing && modal!=MODAL_PAUSE && modal!=MODAL_EXIT && modal!=MODAL_RESUME) {
        int result = ((GameFrame)0x00407fa0)();
        if (trial) GI(0x0041d47c)=saved.elapsed;
        run_watch();
        return result;
    }
    DWORD now = GetTickCount();
    int index = GI(0x0041ce50);
    DWORD elapsed = now - (DWORD)GI(0x00428f60);
    ((DWORD *)0x0049f6ac)[index] = elapsed;
    GI(0x00428f60) = (int)now;
    GI(0x0041ce50) = (index + 1) % 2000;
    if (editing) draw_editor();
    else {
        ((GameVoid)0x004025a0)();
        fill(0,0,640,480,255);
        if (modal==MODAL_EXIT || modal==MODAL_RESUME) draw_title();
        else { draw_trial(); draw_result_animation(elapsed); }
        POINT cursor={-1,-1};
        (*(GameCursor *)0x00419114)(&cursor);
        int pressed=left_down && !was_down;
        was_down=left_down;
        draw_modal(cursor,pressed);
        cursor_sprite(cursor);
    }
    IDirectDrawSurface_Flip(*(LPDIRECTDRAWSURFACE *)0x004baf34, NULL, DDFLIP_WAIT);
    return 1;
}

static void __cdecl draw_trial(void)
{
    ((GameVoid)0x00406c00)();
    if (trial) {
        fill(510,424,130,56,255);
        centered(574,432,"ESC: MENU",0);
        centered(574,456,listing ? "PLAY" : "TEST",2);
    }
}

static void __cdecl trial_clear(void)
{
    int stage=GI(0x00425268);
    int *timer=(int *)0x004251a0+stage, *place=(int *)0x004b8ef4+stage;
    int previous_time=*timer, previous_place=*place;
    if (trial && GI(0x004baf20)==0) *timer=INT_MAX;
    ((GameVoid)0x004050a0)();
    if (trial) { *timer=previous_time; *place=previous_place; }
}

static void __cdecl result_prompt(int x,int y,const char *value,int style)
{
    if (trial) centered(256,y,"PRESS ANY KEY FOR MENU",style);
    else text(x,y,value,style);
}

static void __cdecl result_record(int x,int y,const char *value,int style)
{
    if (!trial) text(x,y,value,style);
}

/* Name entry goes straight back to the title screen, from ESC or its MAIN MENU item. */
static void leave_name_entry(void)
{
    ((GameStop)0x0040df10)(17); sound(13,0);
    ((GameDialog)0x0040b220)(6);
    GI(0x00421308)=0x40; GI(0x004baf20)=GI(0x004baf24)=0;
    reset_input();
}

static void leave_ranking(void)
{
    sound(14,0); ((GameStop)0x0040df10)(16);
    GI(0x004baf28)=GI(0x0049d280)=0;
    GI(0x00421308)=0x40; GI(0x004baf20)=GI(0x004baf24)=0;
    reset_input();
}

static void __cdecl start_stage(void);

/* Characters typed on the name entry page, waiting for the next frame. */
static char typed[16];
static int typed_count;

/* The keyboard does what the on-screen keys do, with the same limits: printable ASCII, 7 characters,
   the same sounds, and Enter for the last item, which starts the game. */
static void type_name(void)
{
    char *name=(char *)0x00428f68;
    int *length=(int *)0x0041d480;
    for (int i=0;i<typed_count && GI(0x00421308)==0x80;++i) {
        char key=typed[i];
        if (key=='\r') {
            ((GameStop)0x0040df10)(17); ((GameStop)0x0040df10)(14); sound(14,0);
            GI(0x00425268)=0;
            for (int stage=0;stage<50;++stage) GI(0x004b8ef4+stage*4)=10;
            GI(0x0041d47c)=0; GI(0x0049d298)=10;
            start_stage();
            GI(0x00421308)=2; GI(0x004290d0)=0;
        } else if (key=='\b') {
            if (*length>0) { name[--*length]=0; GI(0x004baf20)=1; sound(12,0); }
            else sound(10,0);
        } else if (*length<7) {
            name[*length]=key; name[++*length]=0; GI(0x004baf20)=1; sound(12,0);
        } else sound(10,0);
    }
    typed_count=0;
}

static void __cdecl draw_name_entry(void)
{
    static int previous_down;
    int down=GI(0x004290d0)!=0, pressed=down && !previous_down;
    previous_down=down;
    /* The page counts the name's length on its first frame, so typing starts on the next one. */
    if (GI(0x004baf20)!=0) type_name(); else typed_count=0;
    if (GI(0x00421308)!=0x80) return;
    ((GameVoid)0x0040b3f0)();
    if (GI(0x00421308)!=0x80) return;
    POINT cursor={-1,-1};
    (*(GameCursor *)0x00419114)(&cursor);
    int hover=hit(cursor,224,416,192,16);
    centered(320,416,"MAIN MENU",hover);
    cursor_sprite(cursor); /* the original drew its cursor before this item */
    if (pressed && hover) leave_name_entry();
}

/* A small shortcut: starting a game under the name BLOCK opens FREE MODE, as if every stage
   had been cleared, and starts this game in it. It works once, while FREE MODE is still shut. */
static void __cdecl start_stage(void)
{
    if (GI(0x0041ce54)==0 && !strcmp((const char *)0x00428f68,"BLOCK")) {
        GI(0x0041ce54)=1; GI(0x0049d284)=2;
    }
    ((GameVoid)0x004012d0)();
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_CLOSE || message == WM_DESTROY) { run_leave_save(); finish_trial(""); }
    if (message == WM_SETFOCUS) unfocused=0;
    if (message == WM_KILLFOCUS) {
        int state=GI(0x00421308);
        if ((state==1 || state==2) && !modal) { /* leave play paused rather than resume it blind */
            if (trial) { if (GI(0x004b8da8)==1) pause_trial(); }
            else if (!editing && top_dialog()<0) CallWindowProcA(previous_proc,window,WM_KEYDOWN,VK_SPACE,0);
        }
        reset_input(); navigation_keys=0; right_return=0; unfocused=1;
    }
    unsigned int key=wparam==VK_ESCAPE ? 1u : wparam==VK_F5 ? 2u : 0u;
    if (key && message==WM_KEYUP) navigation_keys &= ~key;
    if (key && message==WM_KEYDOWN) {
        if (navigation_keys & key) return 0;
        if (editing || trial || modal || top_dialog()>=0 || GI(0x00421308)!=0x40)
            navigation_keys |= key;
    }
    if (message==WM_RBUTTONUP && right_return) { right_return=0; return 0; }
    if (message==WM_RBUTTONDOWN) {
        if (modal) { right_return=1; dismiss_modal(); return 0; }
        if (editing && listing) { right_return=1; sound(13,0); leave_editor(); return 0; }
        if (!editing && !trial && close_original_menu()) { right_return=1; return 0; }
        if (!editing && !trial && GI(0x00421308)==0x100) { right_return=1; leave_ranking(); return 0; }
        if (!editing && !trial && GI(0x00421308)==0x80) { right_return=1; leave_name_entry(); return 0; }
    }
    if (modal) {
        if (message==WM_LBUTTONDOWN) { left_down=1; return 0; }
        if (message==WM_LBUTTONUP) { left_down=0; return 0; }
        if (message==WM_MOUSEMOVE) return 0;
        if (message==WM_KEYDOWN) {
            if (wparam==VK_ESCAPE || ((modal==MODAL_ERROR || modal==MODAL_SAVED) && wparam==VK_RETURN)) dismiss_modal();
            return 0;
        }
        if (message==WM_CHAR) return 0;
    }
    if (trial) {
        if (message==WM_KEYDOWN) {
            if (GI(0x004b8da8)==1) pause_trial();
            return 0;
        }
        if (message==WM_LBUTTONDOWN && (GI(0x00421308)==4 || GI(0x00421308)==8)) return 0;
    }
    if (editing) {
        if (message == WM_LBUTTONDOWN) { left_down=1; return 0; }
        if (message == WM_LBUTTONUP) { left_down=0; return 0; }
        if (message == WM_RBUTTONDOWN) { right_down=1; return 0; }
        if (message == WM_RBUTTONUP) { right_down=0; return 0; }
        if (message == WM_MOUSEMOVE) return 0;
        if (message == WM_KEYDOWN) {
            if (wparam == VK_ESCAPE) {
                if (listing) { sound(13,0); leave_editor(); }
                else request_leave();
            }
            else if (wparam == VK_F5 && !listing) start_trial();
            else if (wparam == 'Z' && GetKeyState(VK_CONTROL) < 0 && !listing && !modal) undo();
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
    if (message==WM_CHAR && GI(0x00421308)==0x80 && !editing && !trial && !modal && top_dialog()<0) {
        int character=(int)wparam;
        if ((character=='\r' || character=='\b' || (character>=0x20 && character<0x7f)) &&
            typed_count<(int)sizeof(typed))
            typed[typed_count++]=(char)character;
        return 0;
    }
    if (message==WM_KEYDOWN && wparam==VK_ESCAPE) {
        if (close_original_menu()) return 0;
        int state=GI(0x00421308);
        if ((state&15)!=0 || state==0x10)
            return CallWindowProcA(previous_proc,window,message,VK_SPACE,lparam);
        if (state==0x100) { leave_ranking(); return 0; }
        if (state==0x80) { leave_name_entry(); return 0; }
        if (state==0x40) open_exit(1);
        return 0;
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

/* On the title screen the panels sit on the menu text, so they are drawn on a plain backing there. */
static void (__cdecl *original_panel)(int);

static void __cdecl draw_panel(int id)
{
    if (GI(0x00421308)==0x40 && !editing && !trial) {
        const NativeDialog *dialog=(const NativeDialog *)(0x004b8d28+id*0x38);
        int x=(dialog->width+dialog->x*2)*4, y=(dialog->height+dialog->y*2)*8;
        int half_x=(int)dialog->half_x, half_y=(int)dialog->half_y;
        if (dialog->state!=1 && half_x>0 && half_y>0) fill(x-half_x,y-half_y,half_x*2,half_y*2,255);
    }
    original_panel(id);
}

static BOOL install_opaque_panels(void)
{
    static const BYTE entry[]={0x83,0xec,0x34,0x8b,0x44,0x24,0x38};
    BYTE *site=(BYTE *)0x0040a970;
    BYTE *trampoline=(BYTE *)VirtualAlloc(NULL,16,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);
    DWORD protection, unused;
    int32_t distance;
    if (!trampoline || memcmp(site,entry,sizeof(entry))!=0) return FALSE;
    memcpy(trampoline,entry,7);
    trampoline[7]=0xe9; distance=(int32_t)((uintptr_t)site+7-((uintptr_t)trampoline+12));
    memcpy(trampoline+8,&distance,4);
    original_panel=(void (__cdecl *)(int))trampoline;
    if (!VirtualProtect(site,7,PAGE_EXECUTE_READWRITE,&protection)) return FALSE;
    site[0]=0xe9; distance=(int32_t)((uintptr_t)draw_panel-((uintptr_t)site+5));
    memcpy(site+1,&distance,4); site[5]=site[6]=0x90;
    VirtualProtect(site,7,protection,&unused);
    return FlushInstructionCache(GetCurrentProcess(),site,7);
}

BOOL editor_install(const char *directory)
{
    if (strlen(directory)+8 >= MAX_PATH) return FALSE;
    sprintf_s(custom_directory,MAX_PATH,"%scustom",directory);
    sprintf_s(run_path,MAX_PATH,"%sblock130-run.sav",directory);
    CreateDirectoryA(custom_directory,NULL);
    if (!hook_call(0x0040900a,0x00407fa0,(uintptr_t)frame)) return FALSE;
    if (!hook_call(0x00408431,0x00405a60,(uintptr_t)draw_title)) return FALSE;
    if (!hook_call(0x00405dea,0x004026c0,(uintptr_t)draw_title_version)) return FALSE;
    if (!hook_call(0x00408266,0x004050a0,(uintptr_t)trial_clear)) return FALSE;
    if (!hook_call(0x0040b701,0x004012d0,(uintptr_t)start_stage)) return FALSE;
    if (!hook_call(0x0040848e,0x0040b3f0,(uintptr_t)draw_name_entry)) return FALSE;
    if (!hook_call(0x00405516,0x004026c0,(uintptr_t)result_prompt)) return FALSE;
    if (!hook_call(0x00405a49,0x004026c0,(uintptr_t)result_prompt)) return FALSE;
    if (!hook_call(0x00405564,0x004026c0,(uintptr_t)result_record)) return FALSE;
    if (!hook_call(0x00405752,0x004026c0,(uintptr_t)result_record)) return FALSE;
    static const uintptr_t draw_calls[] = {0x004081a6,0x0040821d,0x00408261,0x004082b1};
    for (int i=0;i<4;++i)
        if (!hook_call(draw_calls[i],0x00406c00,(uintptr_t)draw_trial)) return FALSE;
    SetLastError(0);
    char settings[MAX_PATH];
    sprintf_s(settings,MAX_PATH,"%sblock130-modern.ini",directory);
    limit_moves=GetPrivateProfileIntA("Input","LimitMouseMoves",1,settings)!=0;
    /* The ranking page's EXIT label: mov edi,"EXIT" becomes mov edi,"MAIN MENU". */
    static const char main_menu[]="MAIN MENU";
    static const BYTE load_exit[]={0xbf,0x24,0xb6,0x41,0x00};
    BYTE *label=(BYTE *)0x0040cae1;
    uintptr_t replacement=(uintptr_t)main_menu;
    DWORD label_protection, label_unused;
    if (memcmp(label,load_exit,5)!=0 || !VirtualProtect(label,5,PAGE_EXECUTE_READWRITE,&label_protection)) return FALSE;
    memcpy(label+1,&replacement,4);
    VirtualProtect(label,5,label_protection,&label_unused);
    FlushInstructionCache(GetCurrentProcess(),label,5);
    if (!install_opaque_panels()) return FALSE;
    /* mov esi,[PeekMessageA] at the top of the message loop becomes mov esi,peek_message. */
    static const BYTE load_peek[]={0x8b,0x35,0x40,0x91,0x41,0x00};
    BYTE *site=(BYTE *)0x00408fb9, patch[6]={0xbe,0,0,0,0,0x90};
    uintptr_t target=(uintptr_t)peek_message;
    DWORD protection, unused;
    memcpy(patch+1,&target,4);
    if (memcmp(site,load_peek,6)!=0 || !VirtualProtect(site,6,PAGE_EXECUTE_READWRITE,&protection)) return FALSE;
    memcpy(site,patch,6);
    VirtualProtect(site,6,protection,&unused);
    FlushInstructionCache(GetCurrentProcess(),site,6);
    previous_proc=(WNDPROC)SetWindowLongPtrA(*(HWND *)0x0049d29c,GWLP_WNDPROC,(LONG_PTR)window_proc);
    return previous_proc != NULL || GetLastError()==0;
}
