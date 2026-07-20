//
// pathfind.h — grid pathfinding: BFS, greedy best-first, and A*.
//
// Ported into csoup on 2026-07-19 (roadmap M4) from the standalone
// greedy-bfs lesson program, retargeted at the runtime-sized Map. Four
// things changed on the way in:
//
//   1. Passability comes from the shared isPassable() in grid.h instead
//      of a local `grid[r][c] != '#'` test. The old rule would have
//      routed happily through water and trees — tiles the player cannot
//      cross — so the pathfinder and the collision detector would have
//      disagreed about what the world is.
//   2. A* was added: greedy BFS prioritises on h alone, A* on g + h.
//      That one change is the whole difference.
//   3. The O(n) linear-scan priority queue became a binary min-heap.
//      Fine at 16x40; not fine at the 80x50 a BSP level produces.
//   4. Fixed-size stack arrays became allocations sized to the map.
//
// All three algorithms are kept, deliberately. Having them side by side
// makes the cost of the heuristic visible, and BFS is the correctness
// oracle for A*: on an unweighted grid the two must agree on path length,
// because Manhattan distance never over-estimates when movement is
// 4-directional.
//

#ifndef CSOUP_PATHFIND_H
#define CSOUP_PATHFIND_H

#include "grid.h"

/* A (row, col) coordinate on the grid. */
typedef struct {
    int r;
    int c;
} Point;

/* Which search to run.
 *
 *   PATH_BFS         — no heuristic. Explores in expanding rings, so the
 *                      first time it reaches the goal it used the fewest
 *                      possible steps. Optimal, but explores widely.
 *   PATH_GREEDY_BFS  — heuristic only. Rushes toward the goal and is
 *                      usually fastest, but can be fooled by walls it
 *                      cannot see around, so the path may be longer.
 *   PATH_ASTAR       — cost so far plus heuristic. Optimal like BFS,
 *                      while exploring far less of the map.
 */
typedef enum {
    PATH_BFS = 0,
    PATH_GREEDY_BFS,
    PATH_ASTAR,
} PathAlgo;

/* How much work a search did — the interesting number when comparing the
 * three algorithms on the same map. */
typedef struct {
    int explored;   /* cells expanded (popped and examined) */
} PathStats;

/* Find a path from `start` to `goal`.
 *
 * On success, writes the route into `path` as a sequence of points from
 * start to goal inclusive, and returns the number of *steps* — one less
 * than the number of points written. A start that equals the goal is a
 * valid path of 0 steps and 1 point.
 *
 * Returns -1 if no path exists, if either endpoint is out of bounds or
 * impassable, or if `cap` is too small to hold the route. `cap` is the
 * number of Points `path` can hold; m->rows * m->cols is always enough,
 * since no shortest path revisits a cell.
 *
 * `stats` may be NULL if the caller doesn't want the exploration count.
 */
int findPathEx(const Map *m, Point start, Point goal,
               Point *path, int cap, PathAlgo algo, PathStats *stats);

/* findPathEx with A* and no stats — the one you want by default. */
int findPath(const Map *m, Point start, Point goal, Point *path, int cap);

/* Print the map with the route drawn over it: 'S' at the start, 'G' at
 * the goal, '*' on every cell between. Terrain is otherwise unchanged, so
 * you can see what the path routed around. `len` is the step count that
 * findPathEx returned. */
void pathPrint(const Map *m, const Point *path, int len);

#endif /* CSOUP_PATHFIND_H */
