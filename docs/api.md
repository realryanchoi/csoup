# csoup API reference

The public surface of each module, for calling csoup from code rather than
through the `mapedit` menu. Headers carry the same information alongside the
declarations; this page is the flat view.

Conventions used throughout:

- Coordinates are `(row, col)` — row first from the top, column from the left.
- Functions returning `int` as a status use **0 for success**, non-zero for
  failure, and print a short diagnostic to `stderr`.
- Functions returning a pointer return **`NULL` on failure**, and the caller
  owns what they return.

---

## `grid.h` — the map type and grid operations

### Types

```c
typedef struct { char symbol; } Tile;
typedef struct { int rows, cols; Tile *cells; } Map;
```

`cells` is one row-major allocation indexed `cells[row * cols + col]`. Read it
through `mapGet()`/`mapSet()` rather than indexing directly unless you're inside
a hot loop and have already bounds-checked.

### Constants

`DEFAULT_ROWS` (16) and `DEFAULT_COLS` (40) are the size of a *new* map, not a
constraint on any map. Palette: `TILE_GRASS`/`TILE_FLOOR` (`.`), `TILE_WALL`
(`#`), `TILE_WATER` (`~`), `TILE_TREE` (`T`), `TILE_DOOR` (`+`),
`TILE_STAIRS_UP` (`<`), `TILE_STAIRS_DOWN` (`>`), `TILE_ELEVATOR` (`E`),
`TILE_MARKER` (`@`).

### Lifetime

| Function | Notes |
|----------|-------|
| `Map *map_create(int rows, int cols)` | Allocates a map filled with floor. `NULL` if either dimension is ≤ 0 or allocation fails. Caller owns it. |
| `void map_destroy(Map *m)` | Frees a map. Safe on `NULL`. |

### Cell access

| Function | Notes |
|----------|-------|
| `char mapGet(const Map *m, int row, int col)` | **Returns `TILE_WALL` out of bounds** rather than failing, so neighbourhood scans need no bounds check. |
| `void mapSet(Map *m, int row, int col, char tile)` | Out-of-bounds writes are silently ignored. |
| `void setTile(Map *m, int row, int col, char tile)` | Like `mapSet` but *prints* a diagnostic for out-of-bounds coordinates. For input that came from a human. |
| `int isInBounds(const Map *m, int row, int col)` | 1 or 0. Returns 0 for a `NULL` map. |

### Tile semantics

| Function | Notes |
|----------|-------|
| `int isPassable(char tile)` | **The single passability rule.** Unknown symbols default to passable, so decorated maps don't trap the player. |
| `const char *tileName(char tile)` | Never `NULL`; returns `"unknown"` for symbols outside the palette. |
| `void printLegend(void)` | Prints the palette, driven by the same table. |

### Whole-map operations

| Function | Notes |
|----------|-------|
| `void clearMap(Map *m, char fill)` | Fills every cell. |
| `void drawBorder(Map *m, char tile)` | One-cell border around the edge. |
| `void checkerboard(Map *m, char a, char b)` | Alternates on `(row + col) % 2`. |
| `void generateTerrain(Map *m, int seed)` | Seeded terrain by integer hash — deterministic across platforms, no global RNG state. |
| `void smoothMap(Map *m)` | One majority-rules cellular-automaton pass: a cell becomes wall with 5+ wall neighbours in its 3×3, else grass. Allocates a scratch buffer; leaves the map unchanged if that fails. |
| `void renderMap(const Map *m)` | Prints with row/column labels. |

### Queries and bulk edits

| Function | Notes |
|----------|-------|
| `void fillRect(Map *m, int r1, int c1, int r2, int c2, char tile)` | Corners in any order; swaps as needed. |
| `int countTile(const Map *m, char tile)` | Number of matching cells. |
| `void replaceTile(Map *m, char from, char to)` | In-place replacement of every match. |
| `int findFirstTile(const Map *m, char tile)` | Returns `row * m->cols + col` of the first match in row-major order, or `-1`. Decode with `/ m->cols` and `% m->cols`. |

---

## `level.h` — save and load

**Loaders return a `Map *` sized to the file**, or `NULL`. They do not fill a
caller-supplied grid. If you're replacing an existing map, destroy the old one
only *after* the load succeeds, so a failed load leaves you with a valid map:

```c
Map *loaded = mapLoadAuto(path);
if (loaded) {
    map_destroy(current);
    current = loaded;
}
```

| Function | Notes |
|----------|-------|
| `int mapSaveText(const Map *m, const char *path, const char *name)` | `name` may be `NULL`; it's written as a leading comment. |
| `Map *mapLoadText(const char *path)` | Reads the `ROWS COLS` header and sizes the map to it. |
| `int mapSaveJson(const Map *m, const char *path, const char *name)` | Writes `name`, `rows`, `cols`, `legend`, `rows_data`. |
| `Map *mapLoadJson(const char *path)` | Sizes from `rows_data` — array length for height, longest row for width. |
| `Map *mapLoadAuto(const char *path)` | Dispatches on extension: `.json` → JSON, anything else → text. |

Dimensions above `MAX_DIM` (4096) in either axis are rejected. Format details
are in [`map-format.md`](map-format.md).

---

## `bsp_grid.h` — procedural generation

Two entry points. **`bspGenerateMap()` is the one you usually want**; use
`bspGenerate()` when you need the room rectangles or the exit position, which the
`Map` translation discards.

### Config

```c
BspConfig cfg = bspConfigDefault(rows, cols);
cfg.seed = 42;
Map *level = bspGenerateMap(&cfg);
```

| Field | Default | Meaning |
|-------|---------|---------|
| `rows`, `cols` | as passed | Level dimensions. Both must be ≥ 10. |
| `min_room_size` | 4 | Minimum room dimension. |
| `max_depth` | 5 | BSP recursion cap; at most `2^max_depth` rooms. |
| `split_variance` | 0.3 | 0.0 splits dead centre, 0.5 anywhere legal. |
| `seed` | 1 | **Always honoured.** Seed 0 is a seed, not a request for `time(NULL)`. |
| `exit_row`, `exit_col` | -1, -1 | -1 for both means auto-place on the boundary. |

### Functions

| Function | Notes |
|----------|-------|
| `BspConfig bspConfigDefault(int rows, int cols)` | Returns the defaults above by value. |
| `BspGrid *bspGenerate(const BspConfig *cfg)` | Raw generation. `NULL` if dimensions are under 10×10, or on allocation failure. Free with `bspGridFree()`. |
| `void bspGridFree(BspGrid *grid)` | Safe on `NULL`. |
| `Map *bspGenerateMap(const BspConfig *cfg)` | Generates and paints onto a new `Map`. Free with `map_destroy()`. |

### `BspGrid`

```c
typedef struct {
    int rows, cols;
    BspTile *tiles;       /* row-major, tiles[row * cols + col] */
    int exit_row, exit_col;
    int room_count;
    BspRect *rooms;       /* room_count elements */
} BspGrid;
```

`BspTile` is `BSP_TILE_WALL` / `BSP_TILE_FLOOR` / `BSP_TILE_EXIT` — the
generator's own alphabet, distinct from the csoup palette. `BspRect` is
`{ int row, col, height, width; }`.

> The `BSP_` prefix is not cosmetic. Upstream named these `TILE_WALL` etc., which
> the preprocessor rewrote to `'#' = 0` as soon as `grid.h` reached the same
> translation unit. Don't reintroduce unprefixed names here.

### Palette mapping

`bspGenerateMap()` translates the alphabet onto the shared palette:

| Generator | csoup |
|-----------|-------|
| `BSP_TILE_WALL` | `TILE_WALL` (`#`) |
| `BSP_TILE_FLOOR` | `TILE_FLOOR` (`.`) |
| `BSP_TILE_EXIT` | `TILE_STAIRS_DOWN` (`>`) |

It then carves `TILE_DOOR` (`+`) where a corridor cuts through a room's wall
ring, and places `TILE_MARKER` (`@`) at the centre of the first room so the
level is immediately playable in `engine`.

### Guarantees

- Every passable tile is reachable from every other — verified by flood fill,
  with an emergency corridor carved for any room that isn't.
- The same seed produces the same level, byte for byte.

---

## `pathfind.h` — BFS, greedy best-first, A*

```c
typedef struct { int r, c; } Point;
typedef enum { PATH_BFS, PATH_GREEDY_BFS, PATH_ASTAR } PathAlgo;
typedef struct { int explored; } PathStats;
```

### Functions

| Function | Notes |
|----------|-------|
| `int findPath(const Map *m, Point start, Point goal, Point *path, int cap)` | A*, no stats. The default. |
| `int findPathEx(const Map *m, Point start, Point goal, Point *path, int cap, PathAlgo algo, PathStats *stats)` | Picks the algorithm and reports cells explored. `stats` may be `NULL`. |
| `void pathPrint(const Map *m, const Point *path, int len)` | Draws the route over the map: `S`, `G`, `*`. Pass the step count `findPathEx` returned. |

### The return value

**Both functions return a step count** — the number of moves — and write
`steps + 1` points into `path`, from start to goal inclusive. A start equal to
the goal is a valid path of **0 steps and 1 point**.

`-1` means no path, and covers: goal unreachable, either endpoint out of bounds
or impassable, `cap` too small, or allocation failure.

`cap` is the number of `Point`s `path` can hold. `m->rows * m->cols` is always
sufficient, since no shortest path revisits a cell:

```c
int cap = m->rows * m->cols;
Point *path = malloc(cap * sizeof *path);

PathStats stats;
int steps = findPathEx(m, start, goal, path, cap, PATH_ASTAR, &stats);
if (steps >= 0) {
    printf("%d steps, explored %d cells\n", steps, stats.explored);
    pathPrint(m, path, steps);
}
free(path);
```

### Choosing an algorithm

| | Expands next | Optimal? | Typical use |
|-|--------------|----------|-------------|
| `PATH_BFS` | oldest frontier cell (FIFO) | yes | The correctness oracle. Explores widely. |
| `PATH_GREEDY_BFS` | lowest `h` | **no** | Fastest, accepts detours. |
| `PATH_ASTAR` | lowest `g + h` | yes | The default: optimal, explores far less than BFS. |

On an unweighted grid **BFS and A\* must return the same step count**, because
Manhattan distance never over-estimates when movement is 4-directional. That
equality is a useful assertion in tests. Greedy BFS is under no such obligation
and will often be longer.

Searches read the map through `mapGet()`/`isPassable()` and never mutate it —
so a path will never route through water, trees, or anything else the engine's
collision detection would refuse.

---

## `term.h` — raw terminal input

Platform plumbing; knows nothing about maps. Raw `termios` on POSIX,
`_kbhit`/`_getch` on Windows (written but **untested** — see the deferred item
in `TODO.md`).

| Function | Notes |
|----------|-------|
| `void termRawOn(int nonblocking)` | Non-zero for a polling game loop, zero to block per keystroke. Always pair with `termRawOff()`. |
| `void termRawOff(void)` | Restores the terminal. Safe if raw mode was never on. |
| `int termGetch(void)` | A key code 0–255, or `TERM_NO_KEY` (-1) when nothing is waiting in non-blocking mode, or `TERM_EOF` (-2) when input has ended. |
| `void termSleepMs(int ms)` | Portable millisecond sleep. |
| `void termHome(void)` | Cursor to top-left *without* clearing — this is what makes redraw flicker-free. |
| `void termHideCursor(void)` / `termShowCursor(void)` | Hide/restore the hardware cursor. |

Handle `TERM_EOF`. Both tools stop cleanly on it, which is what lets them be
driven by piped input in tests.

Arrow keys arrive as the three-byte sequence `ESC` `[` `A`–`D` and are decoded
by hand at each call site. Decoding them centrally is one of the criteria listed
for adopting ncurses.
