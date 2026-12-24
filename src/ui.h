#ifndef BLOCK130_UI_H
#define BLOCK130_UI_H

#include <windows.h>

/* The game's own dialog record (0x38 bytes) and one of our panels animated through it. */
typedef struct {
    int x, y, width, height, state, padding;
    double half_x, half_y, velocity_x, velocity_y;
} NativeDialog;
typedef struct { NativeDialog dialog; int phase; } PanelAnimation; /* phase: 0 opening, 1 open, 2 closing, 3 closed */

void ui_text(int x, int y, const char *value, int style);
void ui_centered(int x, int y, const char *value, int style);
void ui_fill(int x, int y, int width, int height, DWORD color);
int ui_hit(POINT p, int x, int y, int width, int height);
void ui_cursor(POINT point);
void ui_sound(unsigned int slot, int loop);
void ui_begin_panel(PanelAnimation *animation);
int ui_panel(PanelAnimation *animation, int x, int y, int width, int height);

void run_forget(void);
int input_limit_moves(void);
void input_set_limit_moves(int enabled);

/* options.c */
void options_startup(const char *directory);
void __cdecl options_draw(void);
void options_back(void);
void __cdecl options_reset_dialog(void);

/* compat.c */
int audio_pack(void);
void audio_set_pack(int index, int persist);
int audio_category(int category);
void audio_set_category(int category, int enabled, int persist);
void audio_draw_slider(int center, int y, const POINT *cursor, int down);
void audio_test(void);

#endif
