//
// grid.c — implementation of the 2-D ASCII grid operations.
//
// Every function here operates on a runtime-sized `Map` and is declared
// in include/grid.h. This is the reusable core of the map editor: main.c
// is just a menu that calls into these.
//
// Created by cypheraxis on 2026-06-08. Extracted into its own module
// (from the original single-file prototype) on 2026-07-14. Converted to
// the heap-allocated Map on 2026-07-19.
//

#include <stdio.h>
#include <stdlib.h>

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

/* ======================================================================
 * Lifetime
 * ====================================================================== */

Map *map_create(int rows, int cols) {
    if (rows <= 0 || cols <= 0) {
        return NULL;
    }

    Map *m = malloc(sizeof *m);
    if (!m) {
        return NULL;
    }

    /* One allocation for the whole grid, row-major. */
    m->cells = malloc((size_t)rows * (size_t)cols * sizeof *m->cells);
    if (!m->cells) {
        free(m);
        return NULL;
    }
    m->rows = rows;
    m->cols = cols;

    clearMap(m, TILE_FLOOR);
    return m;
}

void map_destroy(Map *m) {
    if (!m) {
        return;
    }
    free(m->cells);
    free(m);
}

/* ======================================================================
 * Cell access
 * ====================================================================== */

/* Out-of-bounds reads report a wall. Callers that scan a neighbourhood —
 * smoothMap, the pathfinder — then see the world as closed at its edges
 * without bounds-checking every single read. */
char mapGet(const Map *m, int row, int col) {
    if (!isInBounds(m, row, col)) {
        return TILE_WALL;
    }
    return m->cells[row * m->cols + col].symbol;
}

void mapSet(Map *m, int row, int col, char tile) {
    if (isInBounds(m, row, col)) {
        m->cells[row * m->cols + col].symbol = tile;
    }
}

/* ======================================================================
 * Rendering & legend
 * ====================================================================== */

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

/* Render with column headers (single-digit, wraps via % 10)
 * and row labels. Three loops, all nested. */
void renderMap(const Map *m) {
    if (!m) {
        return;
    }
    printf("\n   ");
    for (int c = 0; c < m->cols; c++) {
        printf("%d", c % 10);     /* modulo to get last digit */
    }
    printf("\n   ");
    for (int c = 0; c < m->cols; c++) {
        printf("-");
    }
    printf("\n");
    for (int r = 0; r < m->rows; r++) {
        printf("%2d|", r);
        for (int c = 0; c < m->cols; c++) {
            printf("%c", mapGet(m, r, c));
        }
        printf("|\n");
    }
    printf("   ");
    for (int c = 0; c < m->cols; c++) {
        printf("-");
    }
    printf("\n");
}

/* ======================================================================
 * Tile semantics
 * ====================================================================== */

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

/* ======================================================================
 * Whole-map operations
 * ====================================================================== */

/* Set every cell of the map to one fill character. The grid is
 * contiguous, so this is one flat pass rather than a nested walk. */
void clearMap(Map *m, char fill) {
    if (!m) {
        return;
    }
    int n = m->rows * m->cols;
    for (int i = 0; i < n; i++) {
        m->cells[i].symbol = fill;
    }
}

/* Draw a one-cell-thick border around the whole map.
 * One nested loop; the if/else picks edge cells. */
void drawBorder(Map *m, char tile) {
    if (!m) {
        return;
    }
    for (int r = 0; r < m->rows; r++) {
        for (int c = 0; c < m->cols; c++) {
            if (r == 0 || r == m->rows - 1 || c == 0 || c == m->cols - 1) {
                mapSet(m, r, c, tile);
            }
        }
    }
}

/* Checkerboard using (r + c) % 2. Pure arithmetic + selection. */
void checkerboard(Map *m, char a, char b) {
    if (!m) {
        return;
    }
    for (int r = 0; r < m->rows; r++) {
        for (int c = 0; c < m->cols; c++) {
            mapSet(m, r, c, ((r + c) % 2 == 0) ? a : b);
        }
    }
}

/* Deterministic pseudo-random terrain — no rand() needed.
 * Each cell's tile is decided by a hash of (row, col, seed)
 * followed by an if/else-if chain.
 *
 * The same seed yields the same map on any platform and libc, cells are
 * independent so terrain can be sampled at any coordinate without
 * generating the map in order, and there is no global RNG state for
 * unrelated code to perturb. See the README design notes. */
void generateTerrain(Map *m, int seed) {
    if (!m) {
        return;
    }
    for (int r = 0; r < m->rows; r++) {
        for (int c = 0; c < m->cols; c++) {
            int hash = (r * 31 + c * 17 + seed * 13) % 100;
            if (hash < 0) {
                hash = hash + 100;   /* defensive: % may go negative */
            }
            char tile;
            if (hash < 15) {
                tile = TILE_WATER;
            } else if (hash < 70) {
                tile = TILE_GRASS;
            } else if (hash < 88) {
                tile = TILE_TREE;
            } else {
                tile = TILE_WALL;
            }
            mapSet(m, r, c, tile);
        }
    }
}

/* One step of a "majority-rules" cellular automaton: every cell
 * becomes a WALL if it has 5+ wall neighbours in its 3x3
 * neighbourhood (including itself), otherwise grass.
 *
 * KEY LESSON: this cannot be done in place. If we updated cells as
 * we went, later cells would read new values that shouldn't exist
 * yet. So we read from the original map and write to a separate
 * scratch buffer, then copy it back.
 *
 * Out-of-bounds neighbours read as TILE_WALL via mapGet, so the map's
 * edges pull toward being solid — which is what you want for a cave. */
void smoothMap(Map *m) {
    if (!m) {
        return;
    }
    int n = m->rows * m->cols;
    Tile *next = malloc((size_t)n * sizeof *next);
    if (!next) {
        fprintf(stderr, "smoothMap: out of memory; map left unchanged\n");
        return;
    }

    for (int r = 0; r < m->rows; r++) {
        for (int c = 0; c < m->cols; c++) {
            int walls = 0;

            /* Inspect the 3x3 neighbourhood around (r, c). */
            for (int dr = -1; dr <= 1; dr++) {
                for (int dc = -1; dc <= 1; dc++) {
                    if (mapGet(m, r + dr, c + dc) == TILE_WALL) {
                        walls = walls + 1;
                    }
                }
            }

            next[r * m->cols + c].symbol =
                (walls >= 5) ? TILE_WALL : TILE_GRASS;
        }
    }

    for (int i = 0; i < n; i++) {
        m->cells[i] = next[i];
    }
    free(next);
}

/* ======================================================================
 * Single tile / region editing
 * ====================================================================== */

/* Bounds check, returns 1 (true) or 0 (false). */
int isInBounds(const Map *m, int row, int col) {
    if (!m) {
        return 0;
    }
    return row >= 0 && row < m->rows && col >= 0 && col < m->cols;
}

/* Set one tile, reporting out-of-bounds coordinates. This is the variant
 * the editor menu calls, so a mistyped coordinate says so instead of
 * silently doing nothing; mapSet is the quiet one for internal use. */
void setTile(Map *m, int row, int col, char tile) {
    if (isInBounds(m, row, col)) {
        mapSet(m, row, col, tile);
    } else {
        printf("(%d,%d) is out of bounds.\n", row, col);
    }
}

/* Fill a rectangle. Handles caller passing the corners in
 * any order by swapping if needed — uses a temp variable. */
void fillRect(Map *m, int r1, int c1, int r2, int c2, char tile) {
    if (!m) {
        return;
    }
    if (r1 > r2) {
        int tmp = r1; r1 = r2; r2 = tmp;
    }
    if (c1 > c2) {
        int tmp = c1; c1 = c2; c2 = tmp;
    }
    for (int r = r1; r <= r2; r++) {
        for (int c = c1; c <= c2; c++) {
            mapSet(m, r, c, tile);
        }
    }
}

/* ======================================================================
 * Queries & bulk edits
 * ====================================================================== */

/* Count how many cells contain `tile`. Accumulator pattern. */
int countTile(const Map *m, char tile) {
    if (!m) {
        return 0;
    }
    int n = 0;
    int total = m->rows * m->cols;
    for (int i = 0; i < total; i++) {
        if (m->cells[i].symbol == tile) {
            n = n + 1;
        }
    }
    return n;
}

/* In-place mutation of every matching cell. */
void replaceTile(Map *m, char from, char to) {
    if (!m) {
        return;
    }
    int total = m->rows * m->cols;
    for (int i = 0; i < total; i++) {
        if (m->cells[i].symbol == from) {
            m->cells[i].symbol = to;
        }
    }
}

/* Linear scan in row-major order; returns row*cols+col
 * (one int encoding two coordinates), or -1 if not found.
 * Caller decodes with `/ m->cols` and `% m->cols`. */
int findFirstTile(const Map *m, char tile) {
    if (!m) {
        return -1;
    }
    int total = m->rows * m->cols;
    for (int i = 0; i < total; i++) {
        if (m->cells[i].symbol == tile) {
            return i;
        }
    }
    return -1;
}
