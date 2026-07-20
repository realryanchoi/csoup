# csoup

A small ASCII game engine in C, built as two cooperating terminal tools:

1. **`mapedit`** — an interactive, menu-driven 2-D ASCII **map editor** with
   seeded terrain generation, **BSP dungeon generation**, **pathfinding**
   (BFS, greedy best-first, and A*), an interactive WASD cursor mode, and
   text/JSON save & load.
2. **`engine`** — a real-time **playable engine** that loads a map file and
   lets you walk it with WASD, with **collision detection** against walls and
   other solid tiles.

The two tools are unified: edit a level in `mapedit`, save it, then walk it in
`engine`. Both share a single tile palette and passability rule defined in
`include/grid.h`, so a wall in the editor is a wall in the engine — and, since
the pathfinder consults that same rule, a wall the A* search will not route
through either.

This is a self-directed C project. Its direction is set by what the engine needs
next, not by a course schedule — features land when the design calls for them and
are built the way the problem actually wants, rather than being held back to
match a syllabus week or simplified to avoid an unintroduced language feature.

```
   01234567890123456789
   --------------------
 0|####################|
 1|#..................#|
 2|#.TTT..............#|
 3|#.TTT..~~~.........#|
 4|#......~~~.........#|
 5|####################|
```

---

## Build & Run

The project builds with CMake (≥ 3.28) and any C17 compiler. From the project
root:

```bash
cmake -S . -B build
cmake --build build
```

This produces two executables in `build/`:

```bash
./build/mapedit                  # interactive map editor (menu loop)
./build/engine                   # walk maps/campus.json (POSIX; ESC/q to quit)
./build/engine maps/my_map.json  # walk any .txt or .json map you saved
./build/engine maps/bsp_demo.json  # walk a 30x70 generated dungeon
```

> **Quick builds** (no CMake) also work — both tools share the grid, level-I/O,
> and terminal modules, and link the bundled JSON parser:
> ```bash
> gcc -Wall -Wextra -Iinclude -Ivendor/cJSON \
>     src/main.c src/grid.c src/level.c src/term.c src/bsp_grid.c src/pathfind.c \
>     vendor/cJSON/cJSON.c -o mapedit
> gcc -Wall -Wextra -Iinclude -Ivendor/cJSON \
>     src/engine.c src/grid.c src/level.c src/term.c src/bsp_grid.c src/pathfind.c \
>     vendor/cJSON/cJSON.c -o engine
> ```

The only third-party code is the bundled **`vendor/cJSON`**, used by the level
loader to read and write JSON maps; everything else is pure C and the standard
library.

---

## Map Legend

| Character | Constant           | Meaning              | Walkable? |
|-----------|--------------------|----------------------|-----------|
| `.`       | `TILE_GRASS`/`TILE_FLOOR` | Open ground / floor | yes |
| `#`       | `TILE_WALL`        | Wall / mountain      | **no** |
| `~`       | `TILE_WATER`       | Water                | **no** |
| `T`       | `TILE_TREE`        | Tree / obstacle      | **no** |
| `+`       | `TILE_DOOR`        | Door / doorway       | yes |
| `<`       | `TILE_STAIRS_UP`   | Stairs up            | yes |
| `>`       | `TILE_STAIRS_DOWN` | Stairs down          | yes |
| `E`       | `TILE_ELEVATOR`    | Elevator             | yes |
| `@`       | `TILE_MARKER`      | Player / marker      | yes |

The palette, the default dimensions (`DEFAULT_ROWS`, `DEFAULT_COLS`), and the
passability rule live in one place — `include/grid.h` (with the table itself in
`grid.c`) — and both tools include it. "Walkable?" is exactly what `isPassable()` returns, and it is
what the engine's collision detection consults. The floor, door, stairs, and
elevator tiles make the maps expressive enough to sketch an **indoor floor plan**
such as a campus building; `maps/campus.json` is a worked example, and
`maps/bsp_demo.json` is a generated 30×70 dungeon. The file formats are
documented in [`docs/map-format.md`](docs/map-format.md).

---

## The Map Editor (`mapedit`)

A `do/while` menu loop over the grid operations in `grid.c`. Input is read with
`scanf` and validated: bad (non-numeric) input is rejected and re-prompted
instead of wedging the loop.

| # | Action | Function |
|---|--------|----------|
| 1 | Render the map with row/column labels | `renderMap` |
| 2 | Set a single tile at (row, col) | `setTile` |
| 3 | Fill a rectangle with a tile | `fillRect` |
| 4 | Draw a border around the map | `drawBorder` |
| 5 | Checkerboard between two tiles | `checkerboard` |
| 6 | Generate procedural terrain from a seed | `generateTerrain` |
| 7 | Count cells containing a given tile | `countTile` |
| 8 | Replace every occurrence of one tile with another | `replaceTile` |
| 9 | Find the first occurrence of a tile | `findFirstTile` |
| 10 | Smooth the map (majority-rules cellular-automaton pass) | `smoothMap` |
| 11 | Clear the map | `clearMap` |
| 12 | Show the legend | `printLegend` |
| 13 | Place the player marker at (row, col) | `setTile` |
| 14 | **Interactive cursor edit** (WASD) | `cursorEdit` |
| 15 | Save map to a `.txt` file | `mapSaveText` |
| 16 | Load map from a `.txt` file | `mapLoadText` |
| 17 | Save map to a `.json` file | `mapSaveJson` |
| 18 | Load map from a `.json` file | `mapLoadJson` |
| 19 | **Generate a BSP dungeon** (rooms, corridors, doors, exit) | `bspGenerateMap` |
| 20 | **Find a path** — runs BFS, greedy BFS and A* side by side | `findPathEx` |
| 0 | Quit | — |

Terrain generation is deliberately `stdlib`-free: each cell's tile is chosen by
an integer hash of `(row, col, seed)`, so results are fully deterministic for a
given seed.

### Interactive cursor editing (option 14)

Instead of typing coordinates, drop into a live cursor mode that reuses the
engine's raw-terminal input:

- **WASD** or **arrow keys** move the cursor (shown in reverse video over the
  tile beneath it);
- press a **tile symbol** — `.` `#` `~` `T` `+` `<` `>` `E` `@` — to stamp it at
  the cursor;
- **`x`** erases back to floor;
- **`o`** quick-saves to `maps/edited.txt`;
- **`q`** (or Enter) returns to the menu.

This is the fastest way to hand-draw a floor plan; use options 15–18 afterwards
to save it under a chosen name, or load an existing map to keep editing it.

### BSP level generation (option 19)

Generates a dungeon by Binary Space Partitioning: recursively cut the level into
sub-regions, carve a room into each leaf, then connect sibling rooms with
L-shaped corridors on the way back up the tree. Every room is reachable —
verified by flood fill, with an emergency corridor carved for any room that
isn't. The exit is placed on the boundary adjacent to floor, and doorways are
carved wherever a corridor cuts through a room's wall ring.

Prompts for rows, cols, seed, and minimum room size; press Enter to take the
default shown in brackets. **This replaces the current map**, at whatever size
you asked for — the generated level is a new `Map`, not a stamp into the old one.

```
 0|#######################################################>####|
 1|##....########....###############....###....###....##......#|
 2|##....########....####.......####....###....###....##......#|
 3|##..@.+......+....+.............+....+.+....+.+....+.......#|
 4|##....########....####.#####.####....###....###....##......#|
 5|####++########+#######+#####+######+############+######+####|
```

The same seed always produces the same level, so a level you like is a number
you can write down.

### Pathfinding (option 20)

Prompts for a start and a goal, then runs all three searches and prints each
route over the map — `S` at the start, `G` at the goal, `*` between — along with
its step count and how many cells it had to explore. Seeing the three together
is the point: it makes the heuristic's cost and benefit concrete rather than
theoretical.

---

## The Engine (`engine`)

`engine.c` is a real-time loop that loads a map and lets you walk it,
demonstrating the pieces a terminal game needs:

- **Map loading** — `engine [map-file]` loads any `.txt` or `.json` map via
  `mapLoadAuto` (defaulting to `maps/campus.json`). The player spawns on the
  map's `@` marker if it has one, otherwise on the first walkable tile.
- **Collision detection** — a move only happens if the destination is in bounds
  *and* `isPassable()`; walls, water and trees block you, while floor, doors,
  stairs and the elevator let you through. The HUD names the tile underfoot, so
  you can tell when you're standing on a door or a stairwell.
- **Flicker-free redraw** — each frame homes the cursor via `\033[H` and
  overwrites the previous frame in place instead of clearing the screen.
- **Non-blocking input** — the shared `term.c` module (raw `termios` on POSIX,
  `_kbhit`/`_getch` on Windows) keeps the loop running whether or not a key is
  pressed, and stops cleanly on end-of-input.
- **Fixed frame rate** — `TARGET_FPS` frames per second via a millisecond sleep,
  with the terminal cursor hidden while playing and restored on exit.

Controls: **W/A/S/D** or **arrow keys** to move, **ESC** or **q** to quit. (The
engine targets POSIX terminals; the input layer also has a Windows path but is
primarily tested on Linux/macOS.)

---

## Documentation

| Document | What's in it |
|----------|--------------|
| [`BUILD.md`](BUILD.md) | Full build instructions, the sanitizer build, troubleshooting. |
| [`docs/architecture.md`](docs/architecture.md) | Module layout, dependency graph, coordinate conventions, and the load-bearing invariants. |
| [`docs/api.md`](docs/api.md) | The public API of every module, for calling csoup from code. |
| [`docs/map-format.md`](docs/map-format.md) | The text and JSON map formats and the tile palette. |
| [`TODO.md`](TODO.md) | The roadmap, plus what was considered and **rejected**, with reasoning. |
| [`CHANGELOG.md`](CHANGELOG.md) | What changed and why. |

The **Design Notes** below are the short version of the reasoning;
`docs/architecture.md` is the structural detail.

---

## Design Notes

The decisions worth knowing before changing anything, and the reasoning behind
them. Where a choice is a known limitation rather than a preference, it says so.

### One definition of a tile

The palette, the passability rule, and the human-readable tile names all come
from a single `TILE_TABLE` in `grid.c`, exposed through `isPassable()` and
`tileName()`. Adding a tile type means touching one table, not three switch
statements. This is what keeps "a wall in the editor is a wall in the engine"
true by construction rather than by discipline.

### Runtime-sized maps

The map is a heap-allocated `Map` carrying its own `rows`/`cols` and one
row-major allocation of `Tile`, indexed `cells[row * cols + col]`. `ROWS`/`COLS`
survive only as `DEFAULT_ROWS`/`DEFAULT_COLS` — the size of a *new* map, not the
shape of every map.

This was the project's main structural limitation and the gate on everything
after it. A BSP generator that wants an 80×50 grid cannot express one against a
compile-time 16×40 array, so procedural generation and pathfinding were both
genuinely blocked until it was lifted.

**Why one row-major allocation rather than `Tile **`:** one `malloc`/`free` pair
instead of `rows + 1`, contiguous memory so a whole map is one `fwrite` and one
cache-friendly scan, and no partial-failure cleanup path where some rows are
allocated and others aren't. `Tile **` would have bought nothing here except
`m[y][x]` syntax.

`Tile` is one byte — just a symbol. It stays that way until a milestone proves a
second field earns its place (per-cell occupancy, visited flags, lighting are all
candidates when entities land), because while it holds only a symbol the
in-memory layout still matches the on-disk format.

`mapGet()` returns `TILE_WALL` for out-of-bounds coordinates. Every
neighbourhood scan in the codebase — the smoothing pass, all three pathfinding
searches, the door carver — reads a world that is closed at its edges without
bounds-checking each individual read.

### One passability rule, shared by everything

`isPassable()` is consulted by the engine's collision detection, the editor's
feedback, **and** all three pathfinding searches. This matters more than it
looks. The pathfinder was ported from a standalone program whose passability
test was a local `grid[r][c] != '#'` — which would have routed cheerfully through
water and trees, producing paths the player cannot walk. A monster would have
appeared to swim. Sharing the one rule makes that class of bug unrepresentable
rather than merely fixed.

### Three pathfinding algorithms, one function

BFS, greedy best-first, and A* are kept side by side, and they are implemented as
a single function rather than three. They genuinely are one algorithm differing
only in which frontier cell they expand next:

| Algorithm | Expands next | Optimal? |
|-----------|--------------|----------|
| BFS | the oldest frontier cell (FIFO) | yes |
| Greedy BFS | the lowest `h` | no |
| A* | the lowest `g + h` | yes |

Written separately they would have triplicated the neighbour scan and the path
reconstruction and been free to drift apart — and the comparison is only
meaningful if everything except the ordering policy is provably identical.

Keeping all three earns its place twice over: it makes the cost of the heuristic
visible, and **BFS is the correctness oracle for A***. On an unweighted grid the
two must return the same path length, because Manhattan distance never
over-estimates when movement is 4-directional. On a generated 24×60 level:

| Algorithm | Steps | Cells explored |
|-----------|-------|----------------|
| BFS | 72 | 585 |
| Greedy BFS | 78 | 439 |
| A* | 72 | 447 |

Greedy BFS explores least and pays with a 6-step detour; A* matches BFS's optimal
72 while examining roughly a quarter fewer cells.

### Deterministic generation, deliberately

Both generators are reproducible from their seed, by different means and for the
same reason: neither touches `rand()`.

`generateTerrain()` chooses each cell by an integer hash of `(row, col, seed)`.
This is not a workaround — it is the better choice for a level generator, and it
stays:

- the same seed yields the same map on **any** platform and libc, whereas
  `rand()` is implementation-defined and reproduces nothing across machines;
- cells are independent, so terrain can be sampled at any coordinate without
  generating the map in order;
- no global RNG state, so it can't be perturbed by an unrelated `rand()` call
  elsewhere in the program.

The BSP generator needs a *sequence* rather than a positional hash — each split
consumes randomness and depends on the last — so it uses a self-contained
xoshiro256** seeded by splitmix64, carrying its state in a local rather than in
libc globals. Its upstream fell back to `time(NULL)` when the seed was 0; that is
gone, because a level generator that can't reproduce its own output is a level
generator you can't debug. Seed 0 is now just a seed, and re-running one
reproduces the level byte for byte.
