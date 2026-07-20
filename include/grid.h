//
// grid.h — shared grid/map definitions for csoup.
//
// This header is the single source of truth for the map type, the tile
// palette, and every grid operation. Both the interactive map editor
// (main.c + grid.c) and the real-time engine (engine.c) include it so
// the two tools agree on what a "wall" or a "player" looks like.
//
// Created by cypheraxis on 2026-06-01. Completed and de-stubbed 2026-07-14.
// Converted from a fixed `char map[ROWS][COLS]` to a runtime-sized,
// heap-allocated Map on 2026-07-19 (roadmap M2).
//

#ifndef CSOUP_GRID_H
#define CSOUP_GRID_H

/* --- Default map dimensions -------------------------------------------
 * These are *defaults* only — the starting size of a new map and the
 * fallback when a caller doesn't care. They are no longer the grid's
 * shape: a Map carries its own rows/cols, so a BSP level can be 80x50
 * and a hand-drawn campus floor can be 16x40 in the same program.
 */
#define DEFAULT_ROWS 16
#define DEFAULT_COLS 40

/* --- Tile palette -----------------------------------------------------
 * One printable ASCII character per tile type. Keep these in sync with
 * the legend in printLegend(), the table in README.md, and the JSON
 * legend blocks in the maps directory.
 *
 * The palette does double duty: the outdoor terrain tiles (grass, water,
 * tree) are what generateTerrain() paints, while the building tiles
 * (floor, door, stairs, elevator, wall) are what you use to lay out an
 * indoor floor plan such as a campus building.
 */
#define TILE_GRASS  '.'   /* open ground / floor / walkable space       */
#define TILE_WALL   '#'   /* wall / mountain / boundary (blocks)        */
#define TILE_WATER  '~'   /* water (blocks)                             */
#define TILE_TREE   'T'   /* tree / obstacle (blocks)                   */
#define TILE_MARKER '@'   /* player / cursor marker                     */

/* Building / campus tiles.
 * TILE_FLOOR is just a readable alias for TILE_GRASS: indoors the same
 * '.' reads as "floor" rather than "grass". Doors, stairs and elevators
 * are all walkable — collision detection lets the player step onto them
 * (they are what connect rooms, hallways and floors together). */
#define TILE_FLOOR       '.'  /* indoor floor (alias of grass, walkable) */
#define TILE_DOOR        '+'  /* door / doorway (walkable)               */
#define TILE_STAIRS_UP   '<'  /* stairs going up (walkable)              */
#define TILE_STAIRS_DOWN '>'  /* stairs going down (walkable)            */
#define TILE_ELEVATOR    'E'  /* elevator car / call point (walkable)    */

/* --- The map type -----------------------------------------------------
 * A Tile is one byte today. It stays one byte until a milestone proves a
 * second field earns its place (see M5 in TODO.md) — while it holds only
 * a symbol, the in-memory layout still matches the on-disk format.
 *
 * A Map owns one allocation for the whole grid, stored row-major and
 * indexed cells[row * cols + col]. One malloc/free pair instead of
 * rows + 1, contiguous memory so a scan is cache-friendly, and no
 * partial-failure cleanup path. `Tile **` would buy only m[y][x] syntax.
 */
typedef struct {
    char symbol;
} Tile;

typedef struct {
    int   rows;
    int   cols;
    Tile *cells;
} Map;

/* --- Lifetime --------------------------------------------------------- */
/* Allocate a rows x cols map filled with floor. Returns NULL if the
 * dimensions are non-positive or allocation fails. Caller owns it. */
Map *map_create(int rows, int cols);
/* Free a map returned by map_create. Safe on NULL. */
void map_destroy(Map *m);

/* --- Cell access ------------------------------------------------------
 * mapGet returns TILE_WALL for out-of-bounds coordinates so that callers
 * scanning a neighbourhood (smoothing, pathfinding) see the world as
 * closed rather than having to bounds-check every read. mapSet silently
 * ignores out-of-bounds writes; setTile is the reporting variant used by
 * the editor's menu. */
char mapGet(const Map *m, int row, int col);
void mapSet(Map *m, int row, int col, char tile);

/* --- Rendering & legend ---------------------------------------------- */
void printLegend(void);
void renderMap(const Map *m);

/* --- Tile semantics --------------------------------------------------- */
/* isPassable: 1 if the player may stand on `tile`, 0 if it blocks.
 * This is the single rule that the engine's collision detection, the
 * editor's feedback, and the pathfinder all consult, so "what can I walk
 * on" is defined once. */
int  isPassable(char tile);
/* tileName: a short human-readable name for a tile symbol, for HUDs and
 * legends. Always returns a valid string (never NULL). */
const char *tileName(char tile);

/* --- Whole-map operations -------------------------------------------- */
void clearMap(Map *m, char fill);
void drawBorder(Map *m, char tile);
void checkerboard(Map *m, char a, char b);
void generateTerrain(Map *m, int seed);
void smoothMap(Map *m);

/* --- Single tile / region editing ------------------------------------ */
int  isInBounds(const Map *m, int row, int col);
void setTile(Map *m, int row, int col, char tile);
void fillRect(Map *m, int r1, int c1, int r2, int c2, char tile);

/* --- Queries & bulk edits -------------------------------------------- */
int  countTile(const Map *m, char tile);
void replaceTile(Map *m, char from, char to);
/* Returns row * m->cols + col of the first match in row-major order, or
 * -1 if absent. Decode with `/ m->cols` and `% m->cols`. */
int  findFirstTile(const Map *m, char tile);

#endif /* CSOUP_GRID_H */
