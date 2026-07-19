//
// level.h — saving and loading maps to disk.
//
// This is the File-I/O layer (TODO Phase 4). It turns the in-memory
// `char map[ROWS][COLS]` grid into a file and back again, in two formats:
//
//   - a plain ".txt" format: a "ROWS COLS" header line, then one line of
//     tile characters per row. Easy to read, diff, and hand-edit.
//   - a ".json" format via the bundled vendor/cJSON, matching the shape
//     already sketched in maps/level_test.json (name, rows, cols, legend,
//     rows_data). This is the format the campus maps ship in.
//
// Every function returns 0 on success and non-zero on failure, and prints
// a short diagnostic to stderr so the menu code can stay simple.
//
// Maps on disk may be smaller than the fixed ROWS x COLS grid. On load,
// the grid is first filled with floor, then the file's contents are copied
// into the top-left; anything larger than the grid is clamped. The actual
// used size is reported through the optional out-params so a caller can
// know how much of the grid the file really covered.
//
// Created by cypheraxis on 2026-07-15.
//

#ifndef CSOUP_LEVEL_H
#define CSOUP_LEVEL_H

#include "grid.h"

/* --- Plain text format ------------------------------------------------ */
int mapSaveText(char map[][COLS], const char *path, const char *name);
int mapLoadText(char map[][COLS], const char *path,
                int *outRows, int *outCols);

/* --- JSON format (vendor/cJSON) --------------------------------------- */
int mapSaveJson(char map[][COLS], const char *path, const char *name);
int mapLoadJson(char map[][COLS], const char *path,
                int *outRows, int *outCols);

/* --- Convenience dispatch --------------------------------------------- */
/* Pick text vs JSON by the path's extension (".json" -> JSON, else text)
 * and load it. Lets the engine accept either kind of map on its command
 * line without the caller caring which. */
int mapLoadAuto(char map[][COLS], const char *path,
                int *outRows, int *outCols);

#endif /* CSOUP_LEVEL_H */
