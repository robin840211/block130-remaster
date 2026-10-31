#ifndef BLOCK130_AUDIO_CONTROLS_H
#define BLOCK130_AUDIO_CONTROLS_H

#include <windows.h>

void audio_draw_controls(int center, int slider_y, const POINT *cursor,
                         int down, int pressed);

#endif
