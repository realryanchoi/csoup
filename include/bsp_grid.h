//
// bsp_grid.h — BSP-based procedural level generation.
//
// Binary Space Partitioning: recursively cut the level into sub-regions,
// carve one room into each leaf region, then connect sibling rooms with
// L-shaped corridors walking back up the tree. The result is a set of
// rooms guaranteed to be joined into one network, plus an exit on the
// boundary, verified reachable by flood fill.
//
// Imported into csoup on 2026-07-19 from the standalone bsp_grid project
// (roadmap M3). Three things changed on the way in:
//
//   1. The tile enum was renamed BSP_TILE_*. Upstream spelled it
//      `TILE_WALL`, which the preprocessor rewrote to `'#' = 0` the
//      moment grid.h was in the same translation unit — a syntax error.
//      Renaming is the fix; controlling include order would only have
//      hidden it.
//   2. Seeding is explicit. Upstream fell back to time(NULL) when the
//      seed was 0, which makes generated levels irreproducible. csoup's
//      determinism rule (see the README design notes) says the same seed
//      must always give the same level, so seed 0 is now just a seed.
//   3. Flood fill is iterative. The recursive version could nest once per
//      open cell — around 4,000 frames deep on an 80x50 level.
//
// Two APIs are exposed. bspGenerate() returns the raw BspGrid, which is
// what you want if you care about room rectangles or the exit position.
// bspGenerateMap() is the one the editor calls: it runs the generator and
// paints the result onto a csoup Map using the shared tile palette.
//

#ifndef CSOUP_BSP_GRID_H
#define CSOUP_BSP_GRID_H

#include "grid.h"

/* --- Tile types -------------------------------------------------------
 * The generator's own three-state alphabet, distinct from the csoup
 * palette in grid.h. bspGenerateMap() is what translates between them. */
typedef enum {
    BSP_TILE_WALL  = 0,
    BSP_TILE_FLOOR = 1,
    BSP_TILE_EXIT  = 2,
} BspTile;

/* --- Rectangle primitive ---------------------------------------------
 * In grid coordinates: (row, col) origin with height/width extents, to
 * match the rest of csoup. Upstream used (x, y, w, h). */
typedef struct {
    int row, col, height, width;
} BspRect;

/* --- Configuration ---------------------------------------------------- */
typedef struct {
    int rows;                 /* level height in tiles */
    int cols;                 /* level width  in tiles */
    int min_room_size;        /* minimum room dimension */
    int max_depth;            /* BSP recursion depth cap */
    float split_variance;     /* 0.0 = always split at centre,
                                 0.5 = anywhere in the valid range */
    unsigned long long seed;  /* RNG seed — explicit, always honoured */

    /* Exit placement: -1 for both means "auto-place on the boundary". */
    int exit_row;
    int exit_col;
} BspConfig;

/* --- Output grid ------------------------------------------------------ */
typedef struct {
    int      rows;
    int      cols;
    BspTile *tiles;    /* row-major: tiles[row * cols + col] */
    int      exit_row; /* actual exit position */
    int      exit_col;
    int      room_count;
    BspRect *rooms;    /* the carved rooms (room_count elements) */
} BspGrid;

/* --- API -------------------------------------------------------------- */

/* A sensible default config for the given dimensions: rooms at least 4
 * tiles across, 5 levels of splitting, moderate split variance, seed 1. */
BspConfig bspConfigDefault(int rows, int cols);

/* Generate a level. Returns NULL if the dimensions are below the 10x10
 * floor the algorithm needs, or on allocation failure. Caller owns the
 * result and must pass it to bspGridFree. */
BspGrid *bspGenerate(const BspConfig *cfg);

/* Free a grid returned by bspGenerate. Safe on NULL. */
void bspGridFree(BspGrid *grid);

/* Generate a level and paint it onto a freshly allocated csoup Map,
 * translating the generator's alphabet onto the shared palette:
 *
 *   BSP_TILE_WALL  -> TILE_WALL
 *   BSP_TILE_FLOOR -> TILE_FLOOR
 *   BSP_TILE_EXIT  -> TILE_STAIRS_DOWN
 *
 * and additionally carving TILE_DOOR wherever a corridor crosses a room's
 * wall ring, so the level reads as rooms-with-doorways rather than as
 * undifferentiated open floor. Returns NULL on failure; caller owns the
 * Map and must pass it to map_destroy. */
Map *bspGenerateMap(const BspConfig *cfg);

#endif /* CSOUP_BSP_GRID_H */
