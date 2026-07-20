//
// level.h — saving and loading maps to disk.
//
// This is the File-I/O layer. It turns an in-memory `Map` into a file and
// back again, in two formats:
//
//   - a plain ".txt" format: a "ROWS COLS" header line, then one line of
//     tile characters per row. Easy to read, diff, and hand-edit.
//   - a ".json" format via the bundled vendor/cJSON, matching the shape
//     already sketched in maps/level_test.json (name, rows, cols, legend,
//     rows_data). This is the format the campus maps ship in.
//
// Since M2 the loaders size the map from the file instead of clamping and
// padding into a fixed ROWS x COLS grid: they allocate and return a Map of
// exactly the dimensions the file declares. That is what lets an 80x50 BSP
// level round-trip through disk unchanged. Short rows in the file are
// padded with floor so a ragged hand-edited map still loads.
//
// Savers return 0 on success and non-zero on failure; loaders return a
// freshly allocated Map (caller owns it — pass it to map_destroy) or NULL.
// Both print a short diagnostic to stderr so the menu code can stay simple.
//
// Created by cypheraxis on 2026-07-15. Retargeted at Map on 2026-07-19.
//

#ifndef CSOUP_LEVEL_H
#define CSOUP_LEVEL_H

#include "grid.h"

/* --- Plain text format ------------------------------------------------ */
int  mapSaveText(const Map *m, const char *path, const char *name);
Map *mapLoadText(const char *path);

/* --- JSON format (vendor/cJSON) --------------------------------------- */
int  mapSaveJson(const Map *m, const char *path, const char *name);
Map *mapLoadJson(const char *path);

/* --- Convenience dispatch --------------------------------------------- */
/* Pick text vs JSON by the path's extension (".json" -> JSON, else text)
 * and load it. Lets the engine accept either kind of map on its command
 * line without the caller caring which. */
Map *mapLoadAuto(const char *path);

#endif /* CSOUP_LEVEL_H */
