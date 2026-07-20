//
// bsp_grid.c — BSP procedural level generator (see bsp_grid.h).
//
// Imported into csoup on 2026-07-19 from the standalone bsp_grid project.
// The algorithm is unchanged; the adaptations are documented in the
// header. Coordinates were transposed to csoup's (row, col) convention
// throughout, so there is exactly one axis order in the codebase.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bsp_grid.h"

/* ======================================================================
 * Minimal xoshiro256** PRNG
 *
 * Self-contained and seedable, so a level depends only on its seed and
 * not on global RNG state that unrelated code could perturb. This is the
 * same determinism guarantee generateTerrain()'s integer hash gives.
 * ====================================================================== */

typedef struct {
    unsigned long long s[4];
} Rng;

static unsigned long long rotl(unsigned long long x, int k) {
    return (x << k) | (x >> (64 - k));
}

static unsigned long long rngNext(Rng *r) {
    unsigned long long result = rotl(r->s[1] * 5, 7) * 9;
    unsigned long long t = r->s[1] << 17;
    r->s[2] ^= r->s[0];
    r->s[3] ^= r->s[1];
    r->s[1] ^= r->s[2];
    r->s[0] ^= r->s[3];
    r->s[2] ^= t;
    r->s[3] = rotl(r->s[3], 45);
    return result;
}

/* Returns an int in [lo, hi], inclusive. */
static int rngRange(Rng *r, int lo, int hi) {
    if (lo >= hi) {
        return lo;
    }
    unsigned long long range = (unsigned long long)(hi - lo + 1);
    return lo + (int)(rngNext(r) % range);
}

static void rngSeed(Rng *r, unsigned long long seed) {
    /* splitmix64 to spread a single seed across the 256-bit state.
     * Seeding all-zero would make xoshiro emit zeros forever, and
     * splitmix64 never produces an all-zero state from any input. */
    for (int i = 0; i < 4; i++) {
        seed += 0x9e3779b97f4a7c15ULL;
        unsigned long long z = seed;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        r->s[i] = z ^ (z >> 31);
    }
}

/* ======================================================================
 * BSP tree node (internal, not exposed)
 * ====================================================================== */

typedef struct BspNode {
    BspRect bounds;          /* the region this node owns          */
    BspRect room;            /* carved room (leaves only)          */
    int     has_room;
    struct BspNode *left;
    struct BspNode *right;
} BspNode;

static BspNode *nodeAlloc(BspRect bounds) {
    BspNode *n = calloc(1, sizeof *n);
    if (n) {
        n->bounds = bounds;
    }
    return n;
}

static void nodeFree(BspNode *n) {
    if (!n) {
        return;
    }
    nodeFree(n->left);
    nodeFree(n->right);
    free(n);
}

/* ======================================================================
 * Recursive BSP split
 * ====================================================================== */

static void bspSplit(BspNode *node, int depth, int max_depth,
                     int min_room, float variance, Rng *rng) {
    if (depth >= max_depth) {
        return;
    }

    int h = node->bounds.height;
    int w = node->bounds.width;

    /* A region must fit two minimum rooms plus their walls to be worth
     * splitting at all. Prefer cutting the longer axis so rooms stay
     * roughly square; if the two axes are comparable, pick at random. */
    int can_split_rows = h >= min_room * 2 + 3;
    int can_split_cols = w >= min_room * 2 + 3;
    int split_rows;

    if (h > w && can_split_rows) {
        split_rows = 1;                     /* cut into top/bottom */
    } else if (w > h && can_split_cols) {
        split_rows = 0;                     /* cut into left/right */
    } else if (can_split_rows && can_split_cols) {
        split_rows = rngRange(rng, 0, 1);
    } else if (can_split_rows) {
        split_rows = 1;
    } else if (can_split_cols) {
        split_rows = 0;
    } else {
        return;                             /* too small to split */
    }

    /* Choose where along that axis to cut. variance widens the window
     * around the centre: 0.0 always cuts dead centre, 0.5 cuts anywhere
     * that still leaves a legal room on both sides. */
    int extent = split_rows ? h : w;
    int centre = extent / 2;
    int margin = min_room + 1;      /* room for a wall plus a min room */
    int lo = margin;
    int hi = extent - margin;
    if (lo > hi) {
        return;
    }

    int spread = (int)((hi - lo) * variance);
    int split_lo = centre - spread / 2;
    int split_hi = centre + spread / 2;
    if (split_lo < lo) { split_lo = lo; }
    if (split_hi > hi) { split_hi = hi; }

    int split = rngRange(rng, split_lo, split_hi);

    BspRect b = node->bounds;
    BspRect left_b, right_b;

    if (split_rows) {
        left_b  = (BspRect){ b.row,         b.col, split,          b.width };
        right_b = (BspRect){ b.row + split, b.col, b.height-split, b.width };
    } else {
        left_b  = (BspRect){ b.row, b.col,         b.height, split };
        right_b = (BspRect){ b.row, b.col + split, b.height, b.width - split };
    }

    node->left  = nodeAlloc(left_b);
    node->right = nodeAlloc(right_b);
    if (!node->left || !node->right) {
        return;     /* out of memory: this node just stays a leaf */
    }

    bspSplit(node->left,  depth + 1, max_depth, min_room, variance, rng);
    bspSplit(node->right, depth + 1, max_depth, min_room, variance, rng);
}

/* ======================================================================
 * Room carving
 * ====================================================================== */

static void carveRooms(BspNode *node, BspTile *tiles, int cols,
                       BspRect *rooms, int *room_idx,
                       int min_room, Rng *rng) {
    if (node->left) {
        carveRooms(node->left,  tiles, cols, rooms, room_idx, min_room, rng);
        carveRooms(node->right, tiles, cols, rooms, room_idx, min_room, rng);
        return;
    }

    /* Leaf node — carve a room inside the bounds, leaving a 1-tile wall
     * ring so neighbouring rooms never share a wall-less edge. */
    BspRect b = node->bounds;
    int max_rh = b.height - 2;
    int max_rw = b.width  - 2;
    if (max_rh < min_room || max_rw < min_room) {
        return;
    }

    int rh = rngRange(rng, min_room, max_rh);
    int rw = rngRange(rng, min_room, max_rw);
    int rr = b.row + rngRange(rng, 1, b.height - rh - 1);
    int rc = b.col + rngRange(rng, 1, b.width  - rw - 1);

    node->room = (BspRect){ rr, rc, rh, rw };
    node->has_room = 1;

    for (int r = rr; r < rr + rh; r++) {
        for (int c = rc; c < rc + rw; c++) {
            tiles[r * cols + c] = BSP_TILE_FLOOR;
        }
    }

    rooms[*room_idx] = node->room;
    (*room_idx)++;
}

/* ======================================================================
 * Corridor carving
 * ====================================================================== */

/* The nearest room in a subtree, preferring the left branch. */
static BspRect subtreeRoom(BspNode *node) {
    if (node->has_room) {
        return node->room;
    }
    if (node->left)  { return subtreeRoom(node->left);  }
    if (node->right) { return subtreeRoom(node->right); }
    return node->bounds;    /* unreachable for a well-formed tree */
}

static void carveHCorridor(BspTile *tiles, int rows, int cols,
                           int c1, int c2, int row) {
    if (row < 0 || row >= rows) {
        return;
    }
    int lo = c1 < c2 ? c1 : c2;
    int hi = c1 < c2 ? c2 : c1;
    for (int c = lo; c <= hi; c++) {
        if (c >= 0 && c < cols) {
            tiles[row * cols + c] = BSP_TILE_FLOOR;
        }
    }
}

static void carveVCorridor(BspTile *tiles, int rows, int cols,
                           int col, int r1, int r2) {
    if (col < 0 || col >= cols) {
        return;
    }
    int lo = r1 < r2 ? r1 : r2;
    int hi = r1 < r2 ? r2 : r1;
    for (int r = lo; r <= hi; r++) {
        if (r >= 0 && r < rows) {
            tiles[r * cols + col] = BSP_TILE_FLOOR;
        }
    }
}

static void connectRooms(BspNode *node, BspTile *tiles,
                         int rows, int cols, Rng *rng) {
    if (!node->left || !node->right) {
        return;
    }

    /* Connect within each child first, then join the two children. Going
     * bottom-up means every subtree is already internally connected by
     * the time we link it to its sibling, so one link per node suffices
     * to make the whole tree one component. */
    connectRooms(node->left,  tiles, rows, cols, rng);
    connectRooms(node->right, tiles, rows, cols, rng);

    BspRect lr = subtreeRoom(node->left);
    BspRect rr = subtreeRoom(node->right);

    int r1 = lr.row + lr.height / 2;
    int c1 = lr.col + lr.width  / 2;
    int r2 = rr.row + rr.height / 2;
    int c2 = rr.col + rr.width  / 2;

    /* L-shaped corridor, with the corner on either axis at random. */
    if (rngRange(rng, 0, 1)) {
        carveHCorridor(tiles, rows, cols, c1, c2, r1);
        carveVCorridor(tiles, rows, cols, c2, r1, r2);
    } else {
        carveVCorridor(tiles, rows, cols, c1, r1, r2);
        carveHCorridor(tiles, rows, cols, c1, c2, r2);
    }
}

/* ======================================================================
 * Flood fill reachability
 *
 * Iterative, with an explicit stack. The recursive version upstream
 * nested one call frame per open cell, which on an 80x50 level is around
 * 4,000 frames deep — enough to be a real stack-overflow risk on small
 * thread stacks, and it grows with the map.
 * ====================================================================== */

static void floodFill(const BspTile *tiles, int rows, int cols,
                      char *visited, int start_row, int start_col) {
    int total = rows * cols;
    int *stack = malloc((size_t)total * sizeof *stack);
    if (!stack) {
        return;     /* caller treats "nothing visited" as "unverified" */
    }
    int top = 0;

    stack[top++] = start_row * cols + start_col;

    while (top > 0) {
        int idx = stack[--top];
        if (visited[idx]) {
            continue;
        }
        if (tiles[idx] == BSP_TILE_WALL) {
            continue;
        }
        visited[idx] = 1;

        int r = idx / cols;
        int c = idx % cols;
        static const int DR[4] = { -1, 1,  0, 0 };
        static const int DC[4] = {  0, 0, -1, 1 };
        for (int d = 0; d < 4; d++) {
            int nr = r + DR[d];
            int nc = c + DC[d];
            if (nr < 0 || nr >= rows || nc < 0 || nc >= cols) {
                continue;
            }
            int nidx = nr * cols + nc;
            if (!visited[nidx] && tiles[nidx] != BSP_TILE_WALL) {
                stack[top++] = nidx;
            }
        }
    }

    free(stack);
}

/* ======================================================================
 * Exit placement
 * ====================================================================== */

/* Pick a boundary wall tile that is adjacent to floor, so the exit opens
 * onto the level rather than into solid rock. */
static int placeExitAuto(const BspTile *tiles, int rows, int cols,
                         int *out_row, int *out_col, Rng *rng) {
    int cap = 2 * (rows + cols);
    int *candidates = malloc((size_t)cap * sizeof *candidates);
    if (!candidates) {
        return 0;
    }
    int count = 0;

    static const int DR[4] = { -1, 1,  0, 0 };
    static const int DC[4] = {  0, 0, -1, 1 };

    for (int r = 0; r < rows && count < cap; r++) {
        for (int c = 0; c < cols && count < cap; c++) {
            if (r != 0 && r != rows - 1 && c != 0 && c != cols - 1) {
                continue;                       /* not on the boundary */
            }
            if (tiles[r * cols + c] != BSP_TILE_WALL) {
                continue;
            }
            for (int d = 0; d < 4; d++) {
                int nr = r + DR[d];
                int nc = c + DC[d];
                if (nr >= 0 && nr < rows && nc >= 0 && nc < cols &&
                    tiles[nr * cols + nc] == BSP_TILE_FLOOR) {
                    candidates[count++] = r * cols + c;
                    break;
                }
            }
        }
    }

    if (count == 0) {
        free(candidates);
        return 0;
    }

    int pick = candidates[rngRange(rng, 0, count - 1)];
    *out_row = pick / cols;
    *out_col = pick % cols;
    free(candidates);
    return 1;
}

/* Tunnel inward from the exit until we meet existing floor. */
static void connectExit(BspTile *tiles, int rows, int cols,
                        int exit_row, int exit_col) {
    int dr = 0, dc = 0;
    if (exit_row == 0)             { dr = 1;  }
    else if (exit_row == rows - 1) { dr = -1; }
    else if (exit_col == 0)        { dc = 1;  }
    else if (exit_col == cols - 1) { dc = -1; }
    else {
        return;   /* not on the boundary: manual placement, already inside */
    }

    int r = exit_row + dr;
    int c = exit_col + dc;
    while (r >= 0 && r < rows && c >= 0 && c < cols) {
        if (tiles[r * cols + c] == BSP_TILE_FLOOR) {
            break;
        }
        tiles[r * cols + c] = BSP_TILE_FLOOR;
        r += dr;
        c += dc;
    }
}

/* ======================================================================
 * Public API
 * ====================================================================== */

BspConfig bspConfigDefault(int rows, int cols) {
    BspConfig cfg;
    cfg.rows           = rows;
    cfg.cols           = cols;
    cfg.min_room_size  = 4;
    cfg.max_depth      = 5;
    cfg.split_variance = 0.3f;
    cfg.seed           = 1;     /* explicit and reproducible, never time() */
    cfg.exit_row       = -1;
    cfg.exit_col       = -1;
    return cfg;
}

BspGrid *bspGenerate(const BspConfig *cfg) {
    if (!cfg) {
        return NULL;
    }
    int rows = cfg->rows, cols = cfg->cols;
    if (rows < 10 || cols < 10) {
        return NULL;
    }
    int min_room = cfg->min_room_size > 0 ? cfg->min_room_size : 4;
    int max_depth = cfg->max_depth > 0 ? cfg->max_depth : 5;

    Rng rng;
    rngSeed(&rng, cfg->seed);

    BspGrid *grid = calloc(1, sizeof *grid);
    if (!grid) {
        return NULL;
    }
    grid->rows = rows;
    grid->cols = cols;
    grid->tiles = calloc((size_t)rows * (size_t)cols, sizeof *grid->tiles);
    /* Over-allocate the room array; a tree of depth d has at most 2^d
     * leaves, and only leaves carry rooms. */
    int max_rooms = 1 << max_depth;
    grid->rooms = malloc((size_t)max_rooms * sizeof *grid->rooms);
    if (!grid->tiles || !grid->rooms) {
        bspGridFree(grid);
        return NULL;
    }

    /* Everything starts solid; the generator carves space out of it. */
    for (int i = 0; i < rows * cols; i++) {
        grid->tiles[i] = BSP_TILE_WALL;
    }

    BspNode *root = nodeAlloc((BspRect){ 0, 0, rows, cols });
    if (!root) {
        bspGridFree(grid);
        return NULL;
    }

    bspSplit(root, 0, max_depth, min_room, cfg->split_variance, &rng);

    int room_idx = 0;
    carveRooms(root, grid->tiles, cols, grid->rooms, &room_idx,
               min_room, &rng);
    grid->room_count = room_idx;

    connectRooms(root, grid->tiles, rows, cols, &rng);

    /* Place the exit, then make sure it opens onto the level. */
    if (cfg->exit_row >= 0 && cfg->exit_col >= 0 &&
        cfg->exit_row < rows && cfg->exit_col < cols) {
        grid->exit_row = cfg->exit_row;
        grid->exit_col = cfg->exit_col;
    } else if (!placeExitAuto(grid->tiles, rows, cols,
                              &grid->exit_row, &grid->exit_col, &rng)) {
        grid->exit_row = rows / 2;      /* fallback: mid-height, left edge */
        grid->exit_col = 0;
    }

    grid->tiles[grid->exit_row * cols + grid->exit_col] = BSP_TILE_EXIT;
    connectExit(grid->tiles, rows, cols, grid->exit_row, grid->exit_col);

    /* Verify every room can actually reach the exit, and repair any that
     * can't. Without this a room whose corridor was overwritten by a
     * later carve could end up sealed off. */
    char *visited = calloc((size_t)rows * (size_t)cols, sizeof *visited);
    if (visited) {
        floodFill(grid->tiles, rows, cols, visited,
                  grid->exit_row, grid->exit_col);

        for (int i = 0; i < grid->room_count; i++) {
            BspRect room = grid->rooms[i];
            int rcr = room.row + room.height / 2;
            int rcc = room.col + room.width  / 2;
            if (!visited[rcr * cols + rcc]) {
                /* Emergency corridor straight from this room to the exit. */
                carveHCorridor(grid->tiles, rows, cols,
                               rcc, grid->exit_col, rcr);
                carveVCorridor(grid->tiles, rows, cols,
                               grid->exit_col, rcr, grid->exit_row);
            }
        }
        free(visited);
    }

    nodeFree(root);
    return grid;
}

void bspGridFree(BspGrid *grid) {
    if (!grid) {
        return;
    }
    free(grid->tiles);
    free(grid->rooms);
    free(grid);
}

/* ----------------------------------------------------------------------
 * Painting a BspGrid onto a csoup Map
 * -------------------------------------------------------------------- */

/* Is (row, col) on the one-tile wall ring immediately around `room`? */
static int onRoomRing(BspRect room, int row, int col) {
    int top    = room.row - 1;
    int bottom = room.row + room.height;
    int left   = room.col - 1;
    int right  = room.col + room.width;

    if (row < top || row > bottom || col < left || col > right) {
        return 0;
    }
    return row == top || row == bottom || col == left || col == right;
}

/* Carve doorways. A corridor reaches a room by cutting through its wall
 * ring; the cell where it crosses is the doorway. So: any floor tile that
 * sits on a room's ring and has floor on both sides along one axis is
 * where a corridor punched through, and becomes a door.
 *
 * The both-sides test matters — a ring tile that merely touches floor
 * could be a corner the corridor runs alongside, which is not a doorway. */
static void carveDoors(const BspGrid *grid, Map *m) {
    for (int i = 0; i < grid->room_count; i++) {
        BspRect room = grid->rooms[i];

        int top    = room.row - 1;
        int bottom = room.row + room.height;
        int left   = room.col - 1;
        int right  = room.col + room.width;

        for (int r = top; r <= bottom; r++) {
            for (int c = left; c <= right; c++) {
                if (!onRoomRing(room, r, c)) {
                    continue;
                }
                if (mapGet(m, r, c) != TILE_FLOOR) {
                    continue;   /* still wall, or already a door/exit */
                }

                int vertical_gap =
                    mapGet(m, r - 1, c) == TILE_FLOOR &&
                    mapGet(m, r + 1, c) == TILE_FLOOR;
                int horizontal_gap =
                    mapGet(m, r, c - 1) == TILE_FLOOR &&
                    mapGet(m, r, c + 1) == TILE_FLOOR;

                /* Exactly one axis open is a through-passage; both open
                 * is an open junction, which reads better without a door. */
                if (vertical_gap != horizontal_gap) {
                    mapSet(m, r, c, TILE_DOOR);
                }
            }
        }
    }
}

Map *bspGenerateMap(const BspConfig *cfg) {
    BspGrid *grid = bspGenerate(cfg);
    if (!grid) {
        return NULL;
    }

    Map *m = map_create(grid->rows, grid->cols);
    if (!m) {
        bspGridFree(grid);
        return NULL;
    }

    /* Translate the generator's three-state alphabet onto csoup's shared
     * palette, so a wall here blocks for exactly the same reason a wall
     * drawn by hand in the editor blocks. */
    for (int r = 0; r < grid->rows; r++) {
        for (int c = 0; c < grid->cols; c++) {
            char tile;
            switch (grid->tiles[r * grid->cols + c]) {
                case BSP_TILE_FLOOR: tile = TILE_FLOOR;       break;
                case BSP_TILE_EXIT:  tile = TILE_STAIRS_DOWN; break;
                case BSP_TILE_WALL:
                default:             tile = TILE_WALL;        break;
            }
            mapSet(m, r, c, tile);
        }
    }

    carveDoors(grid, m);

    /* Drop the player marker in the first room, so a generated level is
     * immediately playable in the engine without hand-editing. */
    if (grid->room_count > 0) {
        BspRect first = grid->rooms[0];
        mapSet(m, first.row + first.height / 2,
                  first.col + first.width  / 2, TILE_MARKER);
    }

    bspGridFree(grid);
    return m;
}
