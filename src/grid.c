//
// grid.c — implementation of the 2-D ASCII grid operations.
//
// Every function here operates on a fixed-size `char map[ROWS][COLS]`
// grid and is declared in include/grid.h. This is the reusable core of
// the map editor: main.c is just a menu that calls into these.
//
// Created by cypheraxis on 2026-06-08. Extracted into its own module
// (from the original single-file prototype) on 2026-07-14.
//

#include <stdio.h>

#include "grid.h"

/* A single symbol in the tile palette, paired with its name and whether
 * the player may walk on it. Keeping the palette in one table means the
 * legend, the passability rule, and the tile-name lookup can never drift
 * apart — they all read from here. */
struct TileInfo {
    char symbol;
    const char *name;
    int passable;
};

/* The whole palette, in one place. `static` keeps it private to grid.c;
 * everything outside reaches it through printLegend/isPassable/tileName. */
static const struct TileInfo TILE_TABLE[] = {
    {TILE_GRASS,       "grass / floor",  1},
    {TILE_WALL,        "wall",           0},
    {TILE_WATER,       "water",          0},
    {TILE_TREE,        "tree",           0},
    {TILE_DOOR,        "door",           1},
    {TILE_STAIRS_UP,   "stairs up",      1},
    {TILE_STAIRS_DOWN, "stairs down",    1},
    {TILE_ELEVATOR,    "elevator",       1},
    {TILE_MARKER,      "player / marker",1},
};
static const int TILE_TABLE_LEN =
    (int)(sizeof(TILE_TABLE) / sizeof(TILE_TABLE[0]));

/* Print the tile legend by walking the shared palette table. */
void printLegend(void) {
    printf("\nLegend:\n");
    for (int i = 0; i < TILE_TABLE_LEN; i++) {
        printf("  %c = %-16s %s\n",
               TILE_TABLE[i].symbol,
               TILE_TABLE[i].name,
               TILE_TABLE[i].passable ? "(walkable)" : "(blocks)");
    }
}

/* Is `tile` something the player can stand on? Unknown symbols default to
 * passable so a hand-edited map full of decorations doesn't trap the
 * player; only the tiles we explicitly mark as solid block movement. */
int isPassable(char tile) {
    for (int i = 0; i < TILE_TABLE_LEN; i++) {
        if (TILE_TABLE[i].symbol == tile) {
            return TILE_TABLE[i].passable;
        }
    }
    return 1;
}

/* Human-readable name for a tile symbol, or "unknown" if it isn't in the
 * palette. Never returns NULL, so callers can printf it directly. */
const char *tileName(char tile) {
    for (int i = 0; i < TILE_TABLE_LEN; i++) {
        if (TILE_TABLE[i].symbol == tile) {
            return TILE_TABLE[i].name;
        }
    }
    return "unknown";
}

/* Render with column headers (single-digit, wraps via % 10)
 * and row labels. Three loops, all nested. */
void renderMap(char map[][COLS]) {
    printf("\n   ");
    for (int c = 0; c < COLS; c++) {
        printf("%d", c % 10);     /* modulo to get last digit */
    }
    printf("\n   ");
    for (int c = 0; c < COLS; c++) {
        printf("-");
    }
    printf("\n");
    for (int r = 0; r < ROWS; r++) {
        printf("%2d|", r);
        for (int c = 0; c < COLS; c++) {
            printf("%c", map[r][c]);
        }
        printf("|\n");
    }
    printf("   ");
    for (int c = 0; c < COLS; c++) {
        printf("-");
    }
    printf("\n");
}

/* Set every cell of the map to one fill character.
 * Classic nested-loop pattern. */
void clearMap(char map[][COLS], char fill) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            map[r][c] = fill;
        }
    }
}

/* Bounds check, returns 1 (true) or 0 (false).
 * Boolean expression combining four comparisons with &&. */
int isInBounds(int row, int col) {
    if (row >= 0 && row < ROWS && col >= 0 && col < COLS) {
        return 1;
    }
    return 0;
}

/* Set one tile, with bounds checking. Demonstrates calling
 * another function to keep responsibilities separate. */
void setTile(char map[][COLS], int row, int col, char tile) {
    if (isInBounds(row, col)) {
        map[row][col] = tile;
    } else {
        printf("(%d,%d) is out of bounds.\n", row, col);
    }
}

/* Fill a rectangle. Handles caller passing the corners in
 * any order by swapping if needed — uses a temp variable. */
void fillRect(char map[][COLS], int r1, int c1, int r2, int c2, char tile) {
    if (r1 > r2) {
        int tmp = r1; r1 = r2; r2 = tmp;
    }
    if (c1 > c2) {
        int tmp = c1; c1 = c2; c2 = tmp;
    }
    for (int r = r1; r <= r2; r++) {
        for (int c = c1; c <= c2; c++) {
            setTile(map, r, c, tile);
        }
    }
}

/* Draw a one-cell-thick border around the whole map.
 * One nested loop; the if/else picks edge cells. */
void drawBorder(char map[][COLS], char tile) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            if (r == 0 || r == ROWS - 1 || c == 0 || c == COLS - 1) {
                map[r][c] = tile;
            }
        }
    }
}

/* Checkerboard using (r + c) % 2. Pure arithmetic + selection. */
void checkerboard(char map[][COLS], char a, char b) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            if ((r + c) % 2 == 0) {
                map[r][c] = a;
            } else {
                map[r][c] = b;
            }
        }
    }
}

/* Deterministic pseudo-random terrain — no rand() needed.
 * Each cell's tile is decided by a hash of (row, col, seed)
 * followed by an if/else-if chain. This single function
 * exercises arithmetic, nested loops, if/else-if/else, and
 * using a parameter (seed) to vary the output. */
void generateTerrain(char map[][COLS], int seed) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            int hash = (r * 31 + c * 17 + seed * 13) % 100;
            if (hash < 0) {
                hash = hash + 100;   /* defensive: % may go negative */
            }
            if (hash < 15) {
                map[r][c] = TILE_WATER;
            } else if (hash < 70) {
                map[r][c] = TILE_GRASS;
            } else if (hash < 88) {
                map[r][c] = TILE_TREE;
            } else {
                map[r][c] = TILE_WALL;
            }
        }
    }
}

/* Count how many cells contain `tile`. Accumulator pattern. */
int countTile(char map[][COLS], char tile) {
    int n = 0;
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            if (map[r][c] == tile) {
                n = n + 1;
            }
        }
    }
    return n;
}

/* In-place mutation of every matching cell. */
void replaceTile(char map[][COLS], char from, char to) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            if (map[r][c] == from) {
                map[r][c] = to;
            }
        }
    }
}

/* Linear scan in row-major order; returns row*COLS+col
 * (one int encoding two coordinates), or -1 if not found.
 * Caller decodes with `/ COLS` and `% COLS`. */
int findFirstTile(char map[][COLS], char tile) {
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            if (map[r][c] == tile) {
                return r * COLS + c;
            }
        }
    }
    return -1;
}

/* One step of a "majority-rules" cellular automaton: every cell
 * becomes a WALL if it has 5+ wall neighbours in its 3x3
 * neighbourhood (including itself), otherwise grass.
 *
 * KEY LESSON: this cannot be done in place. If we updated cells as
 * we went, later cells would read new values that shouldn't exist
 * yet. So we read from the original `map` and write to a separate
 * `next`, then copy `next` back. */
void smoothMap(char map[][COLS]) {
    char next[ROWS][COLS];

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            int walls = 0;

            /* Inspect the 3x3 neighbourhood around (r, c). */
            for (int dr = -1; dr <= 1; dr++) {
                for (int dc = -1; dc <= 1; dc++) {
                    int nr = r + dr;
                    int nc = c + dc;
                    if (isInBounds(nr, nc) && map[nr][nc] == TILE_WALL) {
                        walls = walls + 1;
                    }
                }
            }

            if (walls >= 5) {
                next[r][c] = TILE_WALL;
            } else {
                next[r][c] = TILE_GRASS;
            }
        }
    }

    /* Copy next back into map. */
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            map[r][c] = next[r][c];
        }
    }
}
