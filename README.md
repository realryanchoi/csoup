# csoup

A small ASCII game engine in C, built as two cooperating terminal tools:

1. **`mapedit`** — an interactive, menu-driven 2-D ASCII **map editor** with
   procedural terrain generation, an interactive WASD cursor mode, and
   text/JSON save & load.
2. **`engine`** — a real-time **playable engine** that loads a map file and
   lets you walk it with WASD, with **collision detection** against walls and
   other solid tiles.

The two tools are unified: edit a level in `mapedit`, save it, then walk it in
`engine`. Both share a single tile palette and passability rule defined in
`include/grid.h`, so a wall in the editor is a wall in the engine. The project
is built progressively alongside an intro C course — each phase lines up with a
new syllabus topic, so the codebase grows as the course does.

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
```

> **Quick builds** (no CMake) also work — both tools share the grid, level-I/O,
> and terminal modules, and link the bundled JSON parser:
> ```bash
> gcc -Wall -Wextra -Iinclude -Ivendor/cJSON \
>     src/main.c src/grid.c src/level.c src/term.c vendor/cJSON/cJSON.c -o mapedit
> gcc -Wall -Wextra -Iinclude -Ivendor/cJSON \
>     src/engine.c src/grid.c src/level.c src/term.c vendor/cJSON/cJSON.c -o engine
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

The palette, the grid dimensions (`ROWS`, `COLS`), and the passability rule live
in one place — `include/grid.h` (with the table itself in `grid.c`) — and both
tools include it. "Walkable?" is exactly what `isPassable()` returns, and it is
what the engine's collision detection consults. The floor, door, stairs, and
elevator tiles make the maps expressive enough to sketch an **indoor floor plan**
such as a campus building; `maps/campus.json` is a worked example.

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

## Concepts Covered (Weeks 1–5)

The editor is engineered so that every function maps to an early-course concept —
it doubles as a study reference.

| Week | Concept | Where it lives |
|------|---------|----------------|
| 1 | `printf`, format specifiers, escape sequences | `renderMap` (`%2d`, `%c`, `\n`) |
| 1 | `scanf` and the `&` operator | `readInt`/`readTile` in `main.c` |
| 1 | `int`, `char` data types | All declarations |
| 1 | Arithmetic, integer division, modulo | `generateTerrain` (`% 100`), `renderMap` (`c % 10`), find-tile decode (`/ COLS`, `% COLS`) |
| 2 | Prototypes vs. definitions; header files | `grid.h` prototypes, `grid.c` definitions |
| 2 | `void` parameter / `void` return | `printMenu`, `printLegend`, `clearMap` |
| 2 | Functions returning a value | `isInBounds`, `countTile`, `findFirstTile` |
| 2 | Scope — locals don't escape their function | `walls` in `smoothMap`, `n` in `countTile` |
| 3 | `if / else if / else` | `generateTerrain`, `main`'s menu dispatch |
| 3 | Boolean expressions, compound conditions | `isInBounds` (`&&` across four comparisons) |
| 4 | `for` loop | `clearMap`, `renderMap`, `fillRect`, `drawBorder` |
| 4 | `while` loop | line-flush loops in `readInt`, neighbour scan in `smoothMap` |
| 4 | `do-while` loop | `main`'s menu loop (runs at least once) |
| 4 | Nested loops | `clearMap`, `fillRect`, `smoothMap` (4× nested) |
| 5 | 1-D array | `tiles[5]` in `printLegend` |
| 5 | 2-D array | `char map[ROWS][COLS]` — the whole map |
| 5 | 2-D array parameter syntax | `char map[][COLS]` — must specify the column size |
| 5 | C string + `'\0'` terminator | `char names[5][20]` in `printLegend` |

### Beyond Weeks 1–5

The editor core stays within the early syllabus, but the newer modules
deliberately reach ahead — they're where the later topics show up in practice:

- **File I/O** (`fopen`/`fgets`/`fread`/`fclose`) — `src/level.c`
- **`string.h`** (`strlen`, `strcmp`, `sscanf`) — `src/level.c`, `src/main.c`
- **`stdlib.h`** (`malloc`/`free`) — reading whole JSON files in `src/level.c`
- **Third-party APIs** — the bundled `cJSON` parser for JSON maps

Still intentionally deferred: `struct`-based tiles (Week 7) and heap-allocated,
runtime-sized `Tile **` grids (Weeks 8–9). The passability data currently lives
in a `static` table in `grid.c` rather than a `struct Tile` field on every cell.

---

## Roadmap

See [`TODO.md`](TODO.md) for the full, itemized plan. In brief:

- **Phase 1 — Core editor** `[DONE]` — 2-D `char` grid, menu loop, no structs/
  pointers/file I/O.
- **Phase 2 — Structs** `[NEXT]` — a `Tile { char symbol; int passable; }` and a
  `Player { int row; int col; }`, moving the grid from `char[][]` to `Tile[][]`.
- **Phase 3 — Pointers & dynamic memory** — heap-allocated `Tile **map` with
  `map_create` / `map_destroy` for runtime-sized maps.
- **Phase 4 — File I/O** `[DONE]` — text and JSON save/load in `src/level.c`,
  the JSON side built on the bundled `vendor/cJSON` (`maps/level_test.json` and
  `maps/campus.json` are samples).
- **Phase 5 — Standard library** — a named tile palette table is in place;
  still to do: swap the hand-rolled hash for `rand()`/`srand()` and add
  `strcmp`-based tile lookup *by name*.
- **Stretch** — editor and engine are now wired together (load an edited map
  into the engine) with **collision detection** and an **interactive cursor
  editor** done; A* pathfinding is the next stretch item.

---

## Project Structure

```
csoup/
├── CMakeLists.txt         # builds two targets: mapedit + engine
├── README.md
├── CHANGELOG.md
├── TODO.md
├── include/
│   ├── grid.h             # shared: dimensions, tile palette, passability
│   ├── level.h            # map save/load (text + JSON)
│   └── term.h             # shared raw-terminal input
├── src/
│   ├── main.c             # mapedit — interactive menu + cursor editor
│   ├── grid.c             # grid operations + tile table (passability/names)
│   ├── level.c            # file I/O: text & JSON map save/load
│   ├── term.c             # raw-terminal input (POSIX + Windows)
│   └── engine.c           # engine — real-time map walker with collision
├── maps/
│   ├── data.txt           # sample text (file-reading practice)
│   ├── level_test.json    # small (6×20) sample level
│   └── campus.json        # 16×40 campus building: rooms, stairs, elevator
├── lib/                   # (reserved for future static libs)
└── vendor/
    └── cJSON/             # bundled JSON parser used by src/level.c
```

---

## Why This Project

Most intro-C projects are abstract: grade managers, calculators, sorters. This
one is concrete — the output changes with every function you write, and each new
course topic immediately makes the tools more capable. The progression from
"2-D char array" toward "heap-allocated struct grid with file I/O" mirrors the
syllabus, and the end result reads like a tool rather than a homework file.
