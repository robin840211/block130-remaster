#ifndef BLOCK130_ORIGINAL_LAYOUT_H
#define BLOCK130_ORIGINAL_LAYOUT_H

#include <stddef.h>
#include <stdint.h>

/* 0x4290d8; initialization at 0x4013cb and 0x4016d1. */
typedef struct Block130OriginalBlock {
    int32_t state;
    int32_t type;
    uint32_t collision_mask;
    int32_t fragment_active[32];
    uint32_t alignment_padding;
    double fragment_x[32];
    double fragment_y[32];
    double fragment_vx[32];
    double fragment_vy[32];
} Block130OriginalBlock;

/* 0x498448; stride 0x28 at 0x4091a7..0x40923d. */
typedef struct Block130OriginalBall {
    double x;
    double y;
    double vx;
    double vy;
    int32_t radius;
    int32_t unknown_24;
} Block130OriginalBall;

typedef char block130_assert_block_size[sizeof(Block130OriginalBlock)==0x490 ? 1 : -1];
typedef char block130_assert_fragment_x[offsetof(Block130OriginalBlock,fragment_x)==0x90 ? 1 : -1];
typedef char block130_assert_fragment_y[offsetof(Block130OriginalBlock,fragment_y)==0x190 ? 1 : -1];
typedef char block130_assert_fragment_vx[offsetof(Block130OriginalBlock,fragment_vx)==0x290 ? 1 : -1];
typedef char block130_assert_fragment_vy[offsetof(Block130OriginalBlock,fragment_vy)==0x390 ? 1 : -1];
typedef char block130_assert_ball_size[sizeof(Block130OriginalBall)==0x28 ? 1 : -1];

#endif
