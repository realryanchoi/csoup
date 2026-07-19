//
// grid.h — shared grid/map definitions for csoup.
//
// This header is the single source of truth for the map dimensions,
// the tile palette, and every grid operation. Both the interactive
// map editor (main.c + grid.c) and the real-time engine (engine.c)
// include it so the two tools agree on what a "wall" or a "player"
// looks like.
//
// Created by cypheraxis on 2026-06-01. Completed and de-stubbed 2026-07-14.
//

#ifndef CSOUP_GRID_H
#define CSOUP_GRID_H

/* --- Map dimensions ---------------------------------------------------
 * Compile-time constants so the map can live on the stack as a plain
 * 2-D array: `char map[ROWS][COLS]`. A 2-D array parameter must always
 * name its column count, which is why every prototype below spells out
 * `char map[][COLS]`.
 */
#define ROWS 16
#define COLS 40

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

/* --- Rendering & legend ---------------------------------------------- */
void printLegend(void);
void renderMap(char map[][COLS]);

/* --- Tile semantics --------------------------------------------------- */
/* isPassable: 1 if the player may stand on `tile`, 0 if it blocks.
 * This is the single rule that both the engine's collision detection and
 * the editor's feedback consult, so "what can I walk on" is defined once. */
int  isPassable(char tile);
/* tileName: a short human-readable name for a tile symbol, for HUDs and
 * legends. Always returns a valid string (never NULL). */
const char *tileName(char tile);

/* --- Whole-map operations -------------------------------------------- */
void clearMap(char map[][COLS], char fill);
void drawBorder(char map[][COLS], char tile);
void checkerboard(char map[][COLS], char a, char b);
void generateTerrain(char map[][COLS], int seed);
void smoothMap(char map[][COLS]);

/* --- Single tile / region editing ------------------------------------ */
int  isInBounds(int row, int col);
void setTile(char map[][COLS], int row, int col, char tile);
void fillRect(char map[][COLS], int r1, int c1, int r2, int c2, char tile);

/* --- Queries & bulk edits -------------------------------------------- */
int  countTile(char map[][COLS], char tile);
void replaceTile(char map[][COLS], char from, char to);
int  findFirstTile(char map[][COLS], char tile);

#endif /* CSOUP_GRID_H */
