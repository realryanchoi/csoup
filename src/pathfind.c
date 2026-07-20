//
// pathfind.c — BFS, greedy best-first, and A* on a csoup Map.
//
// See pathfind.h for what changed when this was ported in from the
// standalone greedy-bfs lesson program on 2026-07-19.
//
// All three algorithms share one skeleton, because they genuinely are one
// algorithm with different ideas about which frontier cell to expand next:
//
//   BFS         pops the oldest frontier cell        (a plain FIFO queue)
//   Greedy BFS  pops the one with the lowest h       (a min-heap on h)
//   A*          pops the one with the lowest g + h   (a min-heap on g+h)
//
// Writing them as one function keeps that comparison honest — the only
// thing that differs is the frontier's ordering policy.
//

#include <stdio.h>
#include <stdlib.h>

#include "pathfind.h"

/* The four cardinal directions: up, down, left, right. Movement is
 * 4-directional, which is what makes Manhattan distance the right
 * heuristic — it is exactly the step count on an empty grid. */
static const int DR[4] = { -1,  1,  0,  0 };
static const int DC[4] = {  0,  0, -1,  1 };

/* Sentinel for "this cell has no parent yet" in the came_from array. */
#define NO_PARENT (-1)

/* ======================================================================
 * The heuristic
 * ====================================================================== */

/* Manhattan distance: horizontal steps + vertical steps.
 *
 * BFS never calls this. Greedy BFS uses only this. A* uses it alongside
 * the real cost so far. Because it can never over-estimate the true
 * distance on a 4-connected grid, A* using it is guaranteed to return an
 * optimal path — the same property that lets BFS act as its oracle. */
static int heuristic(int r, int c, Point goal) {
    int dr = r - goal.r;
    int dc = c - goal.c;
    if (dr < 0) { dr = -dr; }
    if (dc < 0) { dc = -dc; }
    return dr + dc;
}

/* ======================================================================
 * Frontier: a FIFO queue for BFS
 * ====================================================================== */

typedef struct {
    int *items;     /* cell indices (row * cols + col) */
    int  cap;
    int  head;
    int  tail;
    int  size;
} Queue;

static int queueInit(Queue *q, int cap) {
    q->items = malloc((size_t)cap * sizeof *q->items);
    if (!q->items) {
        return 0;
    }
    q->cap  = cap;
    q->head = 0;
    q->tail = 0;
    q->size = 0;
    return 1;
}

static void queueFree(Queue *q) {
    free(q->items);
}

/* Each cell is pushed at most once (we mark it seen before pushing), so
 * a queue sized to the cell count can never overflow. */
static void queuePush(Queue *q, int idx) {
    q->items[q->tail] = idx;
    q->tail = (q->tail + 1) % q->cap;
    q->size++;
}

static int queuePop(Queue *q) {
    int idx = q->items[q->head];
    q->head = (q->head + 1) % q->cap;
    q->size--;
    return idx;
}

/* ======================================================================
 * Frontier: a binary min-heap for greedy BFS and A*
 *
 * The lesson version scanned the whole array on every pop, which is O(n)
 * per pop and O(n^2) over a search. A binary heap makes both push and pop
 * O(log n). On a 16x40 map you would not notice; on the 80x50 a BSP level
 * produces, with 4,000 cells, you would.
 * ====================================================================== */

typedef struct {
    int priority;
    int idx;        /* cell index */
} HeapNode;

typedef struct {
    HeapNode *items;
    int       cap;
    int       size;
} Heap;

static int heapInit(Heap *h, int cap) {
    h->items = malloc((size_t)cap * sizeof *h->items);
    if (!h->items) {
        return 0;
    }
    h->cap  = cap;
    h->size = 0;
    return 1;
}

static void heapFree(Heap *h) {
    free(h->items);
}

/* Grow on demand: a cell can be pushed more than once (we only close it
 * on pop), so the heap is not bounded by the cell count the way the BFS
 * queue is. */
static int heapGrow(Heap *h) {
    int newCap = h->cap * 2;
    HeapNode *grown = realloc(h->items, (size_t)newCap * sizeof *grown);
    if (!grown) {
        return 0;
    }
    h->items = grown;
    h->cap   = newCap;
    return 1;
}

static int heapPush(Heap *h, int idx, int priority) {
    if (h->size >= h->cap && !heapGrow(h)) {
        return 0;
    }

    /* Sift the new entry up until its parent is no larger. */
    int i = h->size++;
    h->items[i].priority = priority;
    h->items[i].idx      = idx;

    while (i > 0) {
        int parent = (i - 1) / 2;
        if (h->items[parent].priority <= h->items[i].priority) {
            break;
        }
        HeapNode tmp   = h->items[parent];
        h->items[parent] = h->items[i];
        h->items[i]      = tmp;
        i = parent;
    }
    return 1;
}

/* Remove and return the lowest-priority cell index. Callers check size
 * first, so there is no underflow path here. */
static int heapPop(Heap *h) {
    int best = h->items[0].idx;

    /* Move the last entry to the root and sift it back down. */
    h->items[0] = h->items[--h->size];

    int i = 0;
    for (;;) {
        int left  = 2 * i + 1;
        int right = 2 * i + 2;
        int least = i;

        if (left  < h->size &&
            h->items[left].priority  < h->items[least].priority) {
            least = left;
        }
        if (right < h->size &&
            h->items[right].priority < h->items[least].priority) {
            least = right;
        }
        if (least == i) {
            break;
        }

        HeapNode tmp  = h->items[least];
        h->items[least] = h->items[i];
        h->items[i]     = tmp;
        i = least;
    }

    return best;
}

/* ======================================================================
 * Path reconstruction
 * ====================================================================== */

/* Walk came_from backwards from the goal, then reverse in place, so the
 * caller receives the route in travel order. Returns the step count, or
 * -1 if the route does not fit in `cap`. */
static int reconstruct(const Map *m, const int *came_from,
                       int start_idx, int goal_idx,
                       Point *path, int cap) {
    /* Count first, so we never write past the caller's buffer. */
    int count = 0;
    for (int idx = goal_idx; idx != NO_PARENT; idx = came_from[idx]) {
        count++;
        if (idx == start_idx) {
            break;
        }
    }
    if (count > cap) {
        return -1;
    }

    int i = count;
    for (int idx = goal_idx; idx != NO_PARENT; idx = came_from[idx]) {
        i--;
        path[i].r = idx / m->cols;
        path[i].c = idx % m->cols;
        if (idx == start_idx) {
            break;
        }
    }

    return count - 1;   /* points written minus one == steps taken */
}

/* ======================================================================
 * The search
 * ====================================================================== */

int findPathEx(const Map *m, Point start, Point goal,
               Point *path, int cap, PathAlgo algo, PathStats *stats) {
    if (stats) {
        stats->explored = 0;
    }
    if (!m || !path || cap <= 0) {
        return -1;
    }
    /* Both endpoints must be somewhere the player could actually stand.
     * This is the shared isPassable() the engine's collision detection
     * uses, so the pathfinder and the player agree on what blocks. */
    if (!isInBounds(m, start.r, start.c) || !isInBounds(m, goal.r, goal.c)) {
        return -1;
    }
    if (!isPassable(mapGet(m, start.r, start.c)) ||
        !isPassable(mapGet(m, goal.r,  goal.c))) {
        return -1;
    }

    int total = m->rows * m->cols;
    int start_idx = start.r * m->cols + start.c;
    int goal_idx  = goal.r  * m->cols + goal.c;

    int  *came_from = malloc((size_t)total * sizeof *came_from);
    int  *g_cost    = malloc((size_t)total * sizeof *g_cost);
    char *closed    = calloc((size_t)total, sizeof *closed);
    if (!came_from || !g_cost || !closed) {
        free(came_from); free(g_cost); free(closed);
        return -1;
    }
    for (int i = 0; i < total; i++) {
        came_from[i] = NO_PARENT;
        g_cost[i]    = -1;      /* -1 == not yet reached */
    }

    Queue q = {0};
    Heap  h = {0};
    int use_heap = (algo != PATH_BFS);

    if (use_heap) {
        if (!heapInit(&h, total)) {
            free(came_from); free(g_cost); free(closed);
            return -1;
        }
    } else if (!queueInit(&q, total)) {
        free(came_from); free(g_cost); free(closed);
        return -1;
    }

    g_cost[start_idx] = 0;
    if (use_heap) {
        /* g is 0 at the start, so g + h and h agree here — both searches
         * seed the frontier with the same priority. */
        heapPush(&h, start_idx, heuristic(start.r, start.c, goal));
    } else {
        closed[start_idx] = 1;      /* BFS marks on push: one visit each */
        queuePush(&q, start_idx);
    }

    int explored = 0;
    int found = 0;

    while (use_heap ? h.size > 0 : q.size > 0) {
        int cur = use_heap ? heapPop(&h) : queuePop(&q);

        /* The heap can hold stale duplicates of a cell we have already
         * settled — cheaper than implementing decrease-key. Skip them. */
        if (use_heap) {
            if (closed[cur]) {
                continue;
            }
            closed[cur] = 1;
        }

        explored++;

        if (cur == goal_idx) {
            found = 1;
            break;
        }

        int cr = cur / m->cols;
        int cc = cur % m->cols;

        for (int d = 0; d < 4; d++) {
            int nr = cr + DR[d];
            int nc = cc + DC[d];
            if (!isInBounds(m, nr, nc)) {
                continue;
            }
            if (!isPassable(mapGet(m, nr, nc))) {
                continue;
            }

            int nidx = nr * m->cols + nc;
            if (closed[nidx]) {
                continue;
            }

            if (use_heap) {
                /* Every step costs 1 on an unweighted grid. */
                int tentative = g_cost[cur] + 1;
                if (g_cost[nidx] >= 0 && tentative >= g_cost[nidx]) {
                    continue;       /* we already know a route at least as good */
                }
                g_cost[nidx]    = tentative;
                came_from[nidx] = cur;

                /* THE difference between the two heuristic searches:
                 * greedy BFS ranks on the estimate alone and so can be
                 * led astray, while A* adds the cost already paid and
                 * stays optimal. */
                int prio = (algo == PATH_ASTAR)
                         ? tentative + heuristic(nr, nc, goal)
                         : heuristic(nr, nc, goal);

                if (!heapPush(&h, nidx, prio)) {
                    goto out_of_memory;
                }
            } else {
                g_cost[nidx]    = g_cost[cur] + 1;
                came_from[nidx] = cur;
                closed[nidx]    = 1;
                queuePush(&q, nidx);
            }
        }
    }

    int result = -1;
    if (found) {
        result = reconstruct(m, came_from, start_idx, goal_idx, path, cap);
    }
    if (stats) {
        stats->explored = explored;
    }

    if (use_heap) { heapFree(&h); } else { queueFree(&q); }
    free(came_from); free(g_cost); free(closed);
    return result;

out_of_memory:
    if (use_heap) { heapFree(&h); } else { queueFree(&q); }
    free(came_from); free(g_cost); free(closed);
    return -1;
}

int findPath(const Map *m, Point start, Point goal, Point *path, int cap) {
    return findPathEx(m, start, goal, path, cap, PATH_ASTAR, NULL);
}

/* ======================================================================
 * Rendering a route
 * ====================================================================== */

void pathPrint(const Map *m, const Point *path, int len) {
    if (!m || !path || len < 0) {
        return;
    }

    int total = m->rows * m->cols;
    char *overlay = calloc((size_t)total, sizeof *overlay);
    if (!overlay) {
        return;
    }

    /* len is a step count, so there are len + 1 points to mark. */
    for (int i = 0; i <= len; i++) {
        if (!isInBounds(m, path[i].r, path[i].c)) {
            continue;
        }
        int idx = path[i].r * m->cols + path[i].c;
        if (i == 0) {
            overlay[idx] = 'S';
        } else if (i == len) {
            overlay[idx] = 'G';
        } else {
            overlay[idx] = '*';
        }
    }

    printf("   ");
    for (int c = 0; c < m->cols; c++) {
        printf("%d", c % 10);
    }
    printf("\n");
    for (int r = 0; r < m->rows; r++) {
        printf("%2d|", r);
        for (int c = 0; c < m->cols; c++) {
            int idx = r * m->cols + c;
            putchar(overlay[idx] ? overlay[idx] : mapGet(m, r, c));
        }
        printf("|\n");
    }
    printf("   S=start  G=goal  *=path\n");

    free(overlay);
}
