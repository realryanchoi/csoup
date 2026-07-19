//
// level.c — implementation of map save/load (see level.h).
//
// Created by cypheraxis on 2026-07-15.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "level.h"
#include "cJSON.h"

/* Biggest single row line we will read from a text/JSON map. Real maps
 * are COLS (40) wide; this leaves generous head-room. */
#define LINE_MAX 1024

/* Fill the entire fixed grid with floor so that a map smaller than
 * ROWS x COLS lands in the top-left corner over a clean background. */
static void fillFloor(char map[][COLS]) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            map[r][c] = TILE_FLOOR;
        }
    }
}

/* Copy one row of text into grid row `r`, clamped to COLS. Characters
 * past the grid width, or a short line, are simply ignored / left as the
 * floor fill. */
static void copyRow(char map[][COLS], int r, const char *text) {
    if (r < 0 || r >= ROWS) {
        return;
    }
    for (int c = 0; c < COLS && text[c] != '\0'; c++) {
        map[r][c] = text[c];
    }
}

/* Strip a trailing CR/LF pair (or either alone) so Windows-saved files
 * with "\r\n" line endings load cleanly on POSIX. */
static void stripNewline(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) {
        s[--n] = '\0';
    }
}

/* Report the used size through the optional out-params. */
static void reportSize(int *outRows, int *outCols, int rows, int cols) {
    if (outRows) {
        *outRows = rows;
    }
    if (outCols) {
        *outCols = cols;
    }
}

/* ======================================================================
 * Plain text format
 * ====================================================================== */

int mapSaveText(char map[][COLS], const char *path, const char *name) {
    FILE *fp = fopen(path, "w");
    if (!fp) {
        fprintf(stderr, "mapSaveText: cannot open '%s' for writing\n", path);
        return 1;
    }

    /* A leading comment line carrying the name is optional metadata; the
     * loader skips any line beginning with '#'. Then the dimension header,
     * then the rows. */
    if (name && name[0] != '\0') {
        fprintf(fp, "# %s\n", name);
    }
    fprintf(fp, "%d %d\n", ROWS, COLS);
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            fputc(map[r][c], fp);
        }
        fputc('\n', fp);
    }

    fclose(fp);
    return 0;
}

int mapLoadText(char map[][COLS], const char *path,
                int *outRows, int *outCols) {
    FILE *fp = fopen(path, "r");
    if (!fp) {
        fprintf(stderr, "mapLoadText: cannot open '%s' for reading\n", path);
        return 1;
    }

    char line[LINE_MAX];
    int rows = 0, cols = 0;

    /* Find the dimension header, skipping blank lines and '#' comments. */
    int haveHeader = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }
        if (sscanf(line, "%d %d", &rows, &cols) == 2) {
            haveHeader = 1;
            break;
        }
        break;  /* first non-comment line wasn't a header -> malformed */
    }
    if (!haveHeader || rows <= 0 || cols <= 0) {
        fprintf(stderr, "mapLoadText: '%s' is missing a valid "
                        "'ROWS COLS' header\n", path);
        fclose(fp);
        return 1;
    }

    fillFloor(map);

    int usedRows = 0;
    for (int r = 0; r < rows; r++) {
        if (!fgets(line, sizeof(line), fp)) {
            break;              /* file ended early — pad with floor */
        }
        stripNewline(line);
        copyRow(map, r, line);
        if (r < ROWS) {
            usedRows = r + 1;
        }
    }

    fclose(fp);
    reportSize(outRows, outCols,
               usedRows,
               cols < COLS ? cols : COLS);
    return 0;
}

/* ======================================================================
 * JSON format (vendor/cJSON)
 * ====================================================================== */

/* Slurp an entire file into a malloc'd, NUL-terminated buffer. Caller
 * frees. Returns NULL on any error. */
static char *readWholeFile(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return NULL;
    }
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    if (size < 0) {
        fclose(fp);
        return NULL;
    }
    rewind(fp);

    char *buf = malloc((size_t)size + 1);
    if (!buf) {
        fclose(fp);
        return NULL;
    }
    size_t got = fread(buf, 1, (size_t)size, fp);
    buf[got] = '\0';
    fclose(fp);
    return buf;
}

/* Build the "legend" object that documents what each symbol means, so the
 * saved file is self-describing (and matches maps/level_test.json). */
static cJSON *buildLegend(void) {
    cJSON *legend = cJSON_CreateObject();
    if (!legend) {
        return NULL;
    }
    char key[2] = {0, 0};
    const char syms[] = {
        TILE_FLOOR, TILE_WALL, TILE_WATER, TILE_TREE,
        TILE_DOOR, TILE_STAIRS_UP, TILE_STAIRS_DOWN,
        TILE_ELEVATOR, TILE_MARKER
    };
    for (size_t i = 0; i < sizeof(syms); i++) {
        key[0] = syms[i];
        cJSON_AddStringToObject(legend, key, tileName(syms[i]));
    }
    return legend;
}

int mapSaveJson(char map[][COLS], const char *path, const char *name) {
    cJSON *root = cJSON_CreateObject();
    if (!root) {
        fprintf(stderr, "mapSaveJson: out of memory\n");
        return 1;
    }

    cJSON_AddStringToObject(root, "name",
                            (name && name[0]) ? name : "untitled");
    cJSON_AddNumberToObject(root, "rows", ROWS);
    cJSON_AddNumberToObject(root, "cols", COLS);
    cJSON_AddItemToObject(root, "legend", buildLegend());

    cJSON *rowsData = cJSON_CreateArray();
    char rowbuf[COLS + 1];
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            rowbuf[c] = map[r][c];
        }
        rowbuf[COLS] = '\0';
        cJSON_AddItemToArray(rowsData, cJSON_CreateString(rowbuf));
    }
    cJSON_AddItemToObject(root, "rows_data", rowsData);

    char *text = cJSON_Print(root);
    cJSON_Delete(root);
    if (!text) {
        fprintf(stderr, "mapSaveJson: failed to serialise JSON\n");
        return 1;
    }

    FILE *fp = fopen(path, "w");
    if (!fp) {
        fprintf(stderr, "mapSaveJson: cannot open '%s' for writing\n", path);
        free(text);
        return 1;
    }
    fputs(text, fp);
    fputc('\n', fp);
    fclose(fp);
    free(text);
    return 0;
}

int mapLoadJson(char map[][COLS], const char *path,
                int *outRows, int *outCols) {
    char *text = readWholeFile(path);
    if (!text) {
        fprintf(stderr, "mapLoadJson: cannot read '%s'\n", path);
        return 1;
    }

    cJSON *root = cJSON_Parse(text);
    free(text);
    if (!root) {
        fprintf(stderr, "mapLoadJson: '%s' is not valid JSON\n", path);
        return 1;
    }

    cJSON *rowsData = cJSON_GetObjectItem(root, "rows_data");
    if (!cJSON_IsArray(rowsData)) {
        fprintf(stderr, "mapLoadJson: '%s' has no 'rows_data' array\n", path);
        cJSON_Delete(root);
        return 1;
    }

    fillFloor(map);

    int fileRows = cJSON_GetArraySize(rowsData);
    int usedRows = 0;
    int usedCols = 0;
    for (int r = 0; r < fileRows && r < ROWS; r++) {
        cJSON *rowItem = cJSON_GetArrayItem(rowsData, r);
        if (!cJSON_IsString(rowItem) || !rowItem->valuestring) {
            continue;
        }
        copyRow(map, r, rowItem->valuestring);
        usedRows = r + 1;
        int len = (int)strlen(rowItem->valuestring);
        if (len > usedCols) {
            usedCols = len;
        }
    }

    cJSON_Delete(root);
    reportSize(outRows, outCols,
               usedRows,
               usedCols < COLS ? usedCols : COLS);
    return 0;
}

/* ======================================================================
 * Convenience dispatch
 * ====================================================================== */

/* Case-insensitive check that `path` ends with `suffix`. */
static int endsWith(const char *path, const char *suffix) {
    size_t lp = strlen(path);
    size_t ls = strlen(suffix);
    if (ls > lp) {
        return 0;
    }
    const char *tail = path + (lp - ls);
    for (size_t i = 0; i < ls; i++) {
        char a = tail[i];
        char b = suffix[i];
        if (a >= 'A' && a <= 'Z') { a = (char)(a - 'A' + 'a'); }
        if (b >= 'A' && b <= 'Z') { b = (char)(b - 'A' + 'a'); }
        if (a != b) {
            return 0;
        }
    }
    return 1;
}

int mapLoadAuto(char map[][COLS], const char *path,
                int *outRows, int *outCols) {
    if (endsWith(path, ".json")) {
        return mapLoadJson(map, path, outRows, outCols);
    }
    return mapLoadText(map, path, outRows, outCols);
}
