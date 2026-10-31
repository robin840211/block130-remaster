#define _CRT_SECURE_NO_WARNINGS
#include "level_file.h"

#include <stdlib.h>
#include <string.h>

static void check(int condition, const char *name)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", name);
        exit(EXIT_FAILURE);
    }
}

static void fill(Level *level, int type)
{
    int i;
    for (i = 0; i < LEVEL_CELLS; ++i)
        level->cells[i] = type;
}

static FILE *make_input(const char *header, const char *first, int count,
                        int extra, const char *ending, const char *tail)
{
    FILE *stream = tmpfile();
    int i;
    check(stream != NULL, "tmpfile");
    check(fputs(header, stream) >= 0, "write fixture header");
    for (i = 0; i < count; ++i) {
        check(fputs(i == 0 ? first : "0", stream) >= 0, "write fixture cell");
        if (i % LEVEL_COLS == LEVEL_COLS - 1) {
            if (extra && i == LEVEL_COLS - 1)
                check(fputs(" 0", stream) >= 0, "write extra cell");
            check(fputs(ending, stream) >= 0, "write fixture newline");
        } else {
            check(fputc(' ', stream) != EOF, "write fixture space");
        }
    }
    check(fputs(tail, stream) >= 0, "write fixture tail");
    rewind(stream);
    return stream;
}

static void reject(FILE *stream, const char *expected, const char *name)
{
    Level draft;
    Level before;
    char error[64];
    fill(&draft, 7);
    before = draft;
    check(!level_read(stream, &draft, error, sizeof(error)), name);
    check(strcmp(error, expected) == 0, "error message");
    check(memcmp(&draft, &before, sizeof(draft)) == 0, "draft unchanged");
    check(fclose(stream) == 0, "close rejected fixture");
}

int main(void)
{
    static const int types[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17};
    Level source;
    Level loaded;
    FILE *stream;
    char error[64];
    char small[4];
    int i;

    fill(&source, -1);
    check(!level_validate(&source, error, sizeof(error)), "empty draft");
    check(strcmp(error, "FAIL: ADD BREAKABLE BLOCK") == 0, "empty message");
    stream = tmpfile();
    check(stream != NULL, "empty tmpfile");
    check(!level_write(stream, &source, error, sizeof(error)), "reject empty save");
    check(ftell(stream) == 0, "validate before write");
    check(fclose(stream) == 0, "close empty fixture");
    for (i = 0; i < (int)(sizeof(types) / sizeof(types[0])); ++i) {
        check(level_type_valid(types[i]), "all palette types valid");
        source.cells[i] = types[i];
    }
    check(level_type_valid(-1), "empty type valid");
    check(!level_type_valid(18) && !level_type_valid(-2), "unknown type invalid");
    stream = tmpfile();
    check(stream != NULL, "roundtrip tmpfile");
    check(level_write(stream, &source, error, sizeof(error)), "write palette");
    check(error[0] == '\0', "write clears error");
    rewind(stream);
    check(level_read(stream, &loaded, error, sizeof(error)), "read palette");
    check(memcmp(&source, &loaded, sizeof(source)) == 0, "palette roundtrip");
    check(fclose(stream) == 0, "close roundtrip");

    stream = make_input("\xef\xbb\xbf" "BLOCK130 LEVEL 1\r\n", "0",
                        LEVEL_CELLS, 0, "\r\n", " \t\r\n");
    check(level_read(stream, &loaded, error, sizeof(error)), "BOM CRLF whitespace");
    check(fclose(stream) == 0, "close CRLF fixture");
    reject(make_input("BLOCK130 LEVEL 2\n", "0", LEVEL_CELLS, 0, "\n", ""),
           "FAIL: INVALID FORMAT", "unknown version");
    reject(make_input("BLOCK130 LEVEL 1 extra\n", "0", LEVEL_CELLS, 0, "\n", ""),
           "FAIL: INVALID FORMAT", "extra header text");
    reject(make_input("BLOCK130 LEVEL 1\n", "999999999999999999999999", LEVEL_CELLS, 0, "\n", ""),
           "FAIL: INVALID FORMAT", "positive overflow");
    reject(make_input("BLOCK130 LEVEL 1\n", "-999999999999999999999999", LEVEL_CELLS, 0, "\n", ""),
           "FAIL: INVALID FORMAT", "negative overflow");
    reject(make_input("BLOCK130 LEVEL 1\n", "18", LEVEL_CELLS, 0, "\n", ""),
           "FAIL: INVALID BLOCK", "invalid type");
    reject(make_input("BLOCK130 LEVEL 1\n", "0", LEVEL_CELLS - 1, 0, "\n", ""),
           "FAIL: INVALID FORMAT", "truncated grid");
    reject(make_input("BLOCK130 LEVEL 1\n", "0", LEVEL_CELLS, 1, "\n", ""),
           "FAIL: INVALID FORMAT", "extra row cell");
    reject(make_input("BLOCK130 LEVEL 1\n", "0", LEVEL_CELLS, 0, "\n", "0\n"),
           "FAIL: INVALID FORMAT", "extra grid token");
    reject(make_input("BLOCK130 LEVEL 1\n", "0x", LEVEL_CELLS, 0, "\n", ""),
           "FAIL: INVALID FORMAT", "arbitrary token character");
    fill(&source, 5);
    check(!level_validate(&source, small, sizeof(small)), "bounded error");
    check(strcmp(small, "FAI") == 0, "bounded error terminated");
    check(!level_validate(&source, NULL, 0), "optional error buffer");
    puts("PASS: level_file");
    return EXIT_SUCCESS;
}
