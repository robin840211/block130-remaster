#ifndef BLOCK130_LEVEL_FILE_H
#define BLOCK130_LEVEL_FILE_H

#include <stddef.h>
#include <stdio.h>

#define LEVEL_COLS 15
#define LEVEL_ROWS 26
#define LEVEL_CELLS (LEVEL_COLS * LEVEL_ROWS)

typedef struct Level {
    int cells[LEVEL_CELLS];
} Level;

int level_type_valid(int type);
int level_validate(const Level *level, char *error, size_t capacity);
int level_read(FILE *stream, Level *out, char *error, size_t capacity);
int level_write(FILE *stream, const Level *level, char *error, size_t capacity);

#endif
