#ifndef BLOCK130_STAGE_LOADER_H
#define BLOCK130_STAGE_LOADER_H

#include <stddef.h>
#include <stdint.h>

enum { BLOCK130_STAGE_COUNT=50, BLOCK130_STAGE_COLUMNS=15,
       BLOCK130_STAGE_ROWS=26, BLOCK130_STAGE_CELLS=390 };

typedef struct Block130Cell {
    int state;                 /* Original 0x4290d8 + index*0x490: 1 empty, 2 active. */
    int type;                  /* Original 0x4290dc + index*0x490. */
    unsigned collision_mask;  /* Original 0x4290e0 + index*0x490. */
    double x, y;               /* First fragment position initialized by 0x4016f1. */
} Block130Cell;

typedef struct Block130Stage {
    Block130Cell cells[BLOCK130_STAGE_CELLS];
    int clear_target_count;   /* Original counter at 0x41d478. */
} Block130Stage;

/* Decode a raw RT_BITMAP DIB. stage_index is the original zero-based index. */
int block130_load_stage(const uint8_t *dib, size_t size, unsigned stage_index,
                       Block130Stage *stage);

#endif
