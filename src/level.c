//
// level.c — implementation of map save/load (see level.h).
//
// Created by cypheraxis on 2026-07-15. Retargeted at the runtime-sized
// Map on 2026-07-19: loaders now allocate to the file's own dimensions
// rather than clamping and padding into a fixed grid.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "level.h"
#include "cJSON.h"

/* Biggest single row line we will read from a text map. A BSP level is
 * 80 wide and the format is one character per tile, so this leaves
 * generous head-room for hand-authored maps too. */
#define LINE_MAX 4096

/* An upper bound on the dimensions we will honour from a file, so a
 * corrupt or hostile header can't ask us to allocate absurd amounts. */
#define MAX_DIM 4096

/* Copy one row of text into grid row `r`, stopping at the row's end or
 * the string's end. Cells past a short line keep the floor fill, so a
 * ragged hand-edited map still loads cleanly. */
static void copyRow(Map *m, int r, const char *text) {
    for (int c = 0; c < m->cols && text[c] != '\0'; c++) {
        mapSet(m, r, c, text[c]);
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

/* Validate dimensions read from a file before we allocate against them. */
static int dimsOk(const char *who, const char *path, int rows, int cols) {
    if (rows <= 0 || cols <= 0 || rows > MAX_DIM || cols > MAX_DIM) {
        fprintf(stderr, "%s: '%s' declares implausible dimensions "
                        "%d x %d\n", who, path, rows, cols);
        return 0;
    }
    return 1;
}

/* ======================================================================
 * Plain text format
 * ====================================================================== */

int mapSaveText(const Map *m, const char *path, const char *name) {
    if (!m) {
        return 1;
    }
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
    fprintf(fp, "%d %d\n", m->rows, m->cols);
    for (int r = 0; r < m->rows; r++) {
        for (int c = 0; c < m->cols; c++) {
            fputc(mapGet(m, r, c), fp);
        }
        fputc('\n', fp);
    }

    fclose(fp);
    return 0;
}

Map *mapLoadText(const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp) {
        fprintf(stderr, "mapLoadText: cannot open '%s' for reading\n", path);
        return NULL;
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
        }
        break;  /* first non-comment line is the header, or it's malformed */
    }
    if (!haveHeader) {
        fprintf(stderr, "mapLoadText: '%s' is missing a valid "
                        "'ROWS COLS' header\n", path);
        fclose(fp);
        return NULL;
    }
    if (!dimsOk("mapLoadText", path, rows, cols)) {
        fclose(fp);
        return NULL;
    }

    /* Size the map to the file, not the other way round. */
    Map *m = map_create(rows, cols);
    if (!m) {
        fprintf(stderr, "mapLoadText: cannot allocate a %d x %d map\n",
                rows, cols);
        fclose(fp);
        return NULL;
    }

    for (int r = 0; r < rows; r++) {
        if (!fgets(line, sizeof(line), fp)) {
            break;              /* file ended early — rest stays floor */
        }
        stripNewline(line);
        copyRow(m, r, line);
    }

    fclose(fp);
    return m;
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

int mapSaveJson(const Map *m, const char *path, const char *name) {
    if (!m) {
        return 1;
    }

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        fprintf(stderr, "mapSaveJson: out of memory\n");
        return 1;
    }

    /* One scratch row, sized to this map rather than a compile-time COLS. */
    char *rowbuf = malloc((size_t)m->cols + 1);
    if (!rowbuf) {
        fprintf(stderr, "mapSaveJson: out of memory\n");
        cJSON_Delete(root);
        return 1;
    }

    cJSON_AddStringToObject(root, "name",
                            (name && name[0]) ? name : "untitled");
    cJSON_AddNumberToObject(root, "rows", m->rows);
    cJSON_AddNumberToObject(root, "cols", m->cols);
    cJSON_AddItemToObject(root, "legend", buildLegend());

    cJSON *rowsData = cJSON_CreateArray();
    for (int r = 0; r < m->rows; r++) {
        for (int c = 0; c < m->cols; c++) {
            rowbuf[c] = mapGet(m, r, c);
        }
        rowbuf[m->cols] = '\0';
        cJSON_AddItemToArray(rowsData, cJSON_CreateString(rowbuf));
    }
    cJSON_AddItemToObject(root, "rows_data", rowsData);
    free(rowbuf);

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

Map *mapLoadJson(const char *path) {
    char *text = readWholeFile(path);
    if (!text) {
        fprintf(stderr, "mapLoadJson: cannot read '%s'\n", path);
        return NULL;
    }

    cJSON *root = cJSON_Parse(text);
    free(text);
    if (!root) {
        fprintf(stderr, "mapLoadJson: '%s' is not valid JSON\n", path);
        return NULL;
    }

    cJSON *rowsData = cJSON_GetObjectItem(root, "rows_data");
    if (!cJSON_IsArray(rowsData)) {
        fprintf(stderr, "mapLoadJson: '%s' has no 'rows_data' array\n", path);
        cJSON_Delete(root);
        return NULL;
    }

    /* Trust rows_data over the declared "rows"/"cols" — the array is the
     * actual content, and the numbers are a summary that could disagree
     * with it in a hand-edited file. Width is the longest row present. */
    int rows = cJSON_GetArraySize(rowsData);
    int cols = 0;
    for (int r = 0; r < rows; r++) {
        cJSON *rowItem = cJSON_GetArrayItem(rowsData, r);
        if (cJSON_IsString(rowItem) && rowItem->valuestring) {
            int len = (int)strlen(rowItem->valuestring);
            if (len > cols) {
                cols = len;
            }
        }
    }
    if (!dimsOk("mapLoadJson", path, rows, cols)) {
        cJSON_Delete(root);
        return NULL;
    }

    Map *m = map_create(rows, cols);
    if (!m) {
        fprintf(stderr, "mapLoadJson: cannot allocate a %d x %d map\n",
                rows, cols);
        cJSON_Delete(root);
        return NULL;
    }

    for (int r = 0; r < rows; r++) {
        cJSON *rowItem = cJSON_GetArrayItem(rowsData, r);
        if (!cJSON_IsString(rowItem) || !rowItem->valuestring) {
            continue;           /* leave the row as floor */
        }
        copyRow(m, r, rowItem->valuestring);
    }

    cJSON_Delete(root);
    return m;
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

Map *mapLoadAuto(const char *path) {
    if (endsWith(path, ".json")) {
        return mapLoadJson(path);
    }
    return mapLoadText(path);
}
