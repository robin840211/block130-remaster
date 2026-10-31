#include "level_file.h"

#include <limits.h>

static int fail(char *error, size_t capacity, const char *message)
{
    size_t i = 0;
    if (error != NULL && capacity > 0) {
        while (i + 1 < capacity && message[i] != '\0') {
            error[i] = message[i];
            ++i;
        }
        error[i] = '\0';
    }
    return 0;
}

static int read_fail(FILE *stream, char *error, size_t capacity)
{
    return fail(error, capacity, ferror(stream) ? "FAIL: READ" : "FAIL: INVALID FORMAT");
}

static int horizontal_space(int ch)
{
    return ch == ' ' || ch == '\t' || ch == '\v' || ch == '\f';
}

static int whitespace(int ch)
{
    return horizontal_space(ch) || ch == '\r' || ch == '\n';
}

int level_type_valid(int type)
{
    switch (type) {
    case -1:
    case 0:
    case 1:
    case 2:
    case 5:
    case 6:
    case 7:
    case 9:
    case 10:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
        return 1;
    default:
        return 0;
    }
}

int level_validate(const Level *level, char *error, size_t capacity)
{
    int i;
    int breakable = 0;
    if (level == NULL)
        return fail(error, capacity, "FAIL: INVALID FORMAT");
    for (i = 0; i < LEVEL_CELLS; ++i) {
        int type = level->cells[i];
        if (!level_type_valid(type))
            return fail(error, capacity, "FAIL: INVALID BLOCK");
        if (type != -1 && type != 5 && (type < 12 || type > 15))
            breakable = 1;
    }
    if (!breakable)
        return fail(error, capacity, "FAIL: ADD BREAKABLE BLOCK");
    fail(error, capacity, "");
    return 1;
}

int level_read(FILE *stream, Level *out, char *error, size_t capacity)
{
    static const char header[] = "BLOCK130 LEVEL 1";
    Level parsed;
    size_t i;
    int row;
    int column;
    int ch;

    if (stream == NULL)
        return fail(error, capacity, "FAIL: READ");
    if (out == NULL)
        return fail(error, capacity, "FAIL: INVALID FORMAT");
    ch = fgetc(stream);
    if (ch == 0xef) {
        if (fgetc(stream) != 0xbb || fgetc(stream) != 0xbf)
            return read_fail(stream, error, capacity);
        ch = fgetc(stream);
    }
    for (i = 0; i < sizeof(header) - 1; ++i) {
        if (ch != (unsigned char)header[i])
            return read_fail(stream, error, capacity);
        ch = fgetc(stream);
    }
    if (ch == '\r')
        ch = fgetc(stream);
    if (ch != '\n')
        return read_fail(stream, error, capacity);
    ch = fgetc(stream);

    for (row = 0; row < LEVEL_ROWS; ++row) {
        for (column = 0; column < LEVEL_COLS; ++column) {
            unsigned int magnitude = 0;
            unsigned int limit;
            int negative = 0;
            int type;
            while (horizontal_space(ch))
                ch = fgetc(stream);
            if (ch == '-' || ch == '+') {
                negative = ch == '-';
                ch = fgetc(stream);
            }
            if (ch < '0' || ch > '9')
                return read_fail(stream, error, capacity);
            limit = (unsigned int)INT_MAX + (negative ? 1U : 0U);
            do {
                unsigned int digit = (unsigned int)(ch - '0');
                if (magnitude > (limit - digit) / 10U)
                    return fail(error, capacity, "FAIL: INVALID FORMAT");
                magnitude = magnitude * 10U + digit;
                ch = fgetc(stream);
            } while (ch >= '0' && ch <= '9');
            if (!whitespace(ch) && ch != EOF)
                return read_fail(stream, error, capacity);
            if (negative)
                type = magnitude == (unsigned int)INT_MAX + 1U ? INT_MIN : -(int)magnitude;
            else
                type = (int)magnitude;
            if (!level_type_valid(type))
                return fail(error, capacity, "FAIL: INVALID BLOCK");
            parsed.cells[row * LEVEL_COLS + column] = type;
            if (column < LEVEL_COLS - 1 && !horizontal_space(ch))
                return read_fail(stream, error, capacity);
        }
        while (horizontal_space(ch))
            ch = fgetc(stream);
        if (ch == '\r') {
            ch = fgetc(stream);
            if (ch != '\n')
                return read_fail(stream, error, capacity);
        }
        if (ch == '\n')
            ch = fgetc(stream);
        else if (row != LEVEL_ROWS - 1 || ch != EOF)
            return read_fail(stream, error, capacity);
    }
    while (whitespace(ch))
        ch = fgetc(stream);
    if (ch != EOF || ferror(stream))
        return read_fail(stream, error, capacity);
    if (!level_validate(&parsed, error, capacity))
        return 0;
    *out = parsed;
    return 1;
}

int level_write(FILE *stream, const Level *level, char *error, size_t capacity)
{
    int row;
    int column;
    if (!level_validate(level, error, capacity))
        return 0;
    if (stream == NULL)
        return fail(error, capacity, "FAIL: WRITE");
    if (fputs("BLOCK130 LEVEL 1\n", stream) < 0)
        return fail(error, capacity, "FAIL: WRITE");
    for (row = 0; row < LEVEL_ROWS; ++row) {
        for (column = 0; column < LEVEL_COLS; ++column) {
            if (fprintf(stream, "%d%c", level->cells[row * LEVEL_COLS + column],
                        column == LEVEL_COLS - 1 ? '\n' : ' ') < 0)
                return fail(error, capacity, "FAIL: WRITE");
        }
    }
    if (fflush(stream) != 0 || ferror(stream))
        return fail(error, capacity, "FAIL: WRITE");
    return 1;
}
