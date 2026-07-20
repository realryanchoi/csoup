# Changelog

All notable changes to this project are documented here. The format is based on
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

### Added

- **Runtime-sized maps (`Map`) — roadmap M2, the milestone everything else was
  waiting on.** `typedef struct { int rows, cols; Tile *cells; } Map` replaces
  the compile-time `char map[ROWS][COLS]`, with `map_create()`/`map_destroy()`
  and one row-major allocation indexed `cells[row * cols + col]`. Every grid
  operation, the level I/O, the editor and the engine now take a `Map *`.
  `ROWS`/`COLS` survive only as `DEFAULT_ROWS`/`DEFAULT_COLS` — the size of a new
  map, not the shape of every map. Verified leak-free under
  `-fsanitize=address,undefined`.
- **BSP dungeon generation (`src/bsp_grid.c` + `include/bsp_grid.h`) — M3.**
  Imported from the standalone `bsp_grid` project. Recursive space partitioning,
  room carving, L-shaped corridor connection, flood-fill connectivity
  verification, and boundary exit placement. `bspGenerateMap()` paints the result
  onto a `Map` using the shared palette, and carves `+` doorways wherever a
  corridor cuts through a room's wall ring. New `mapedit` option **19** prompts
  for size, seed, and minimum room size.
- **Pathfinding (`src/pathfind.c` + `include/pathfind.h`) — M4.** BFS, greedy
  best-first, and A*, ported from the standalone `greedy-bfs.c` and retargeted at
  `Map`. All three share one implementation differing only in frontier ordering,
  so the comparison between them is exact. `findPath()` returns the A* step count
  or `-1`; `findPathEx()` selects the algorithm and reports cells explored. New
  `mapedit` option **20** runs all three between two points and draws each route.
- **`docs/map-format.md`** — the text and JSON map schemas, the palette, and the
  loaders' precedence rules, closing a long-standing housekeeping item.
- **`docs/imported/`** — the prose kept from the two imported projects (the
  BFS/greedy-BFS lesson, `astar.pseudo`, the a-star README). None of it was
  carried over verbatim into code, and the code cannot reconstruct it.
- **`maps/bsp_demo.json`** — a 30×70 generated dungeon, larger than the old fixed
  grid could express.

### Changed

- **Level loaders now size the map from the file.** `mapLoadText`/`mapLoadJson`/
  `mapLoadAuto` return a freshly allocated `Map *` (or `NULL`), replacing the old
  signature that filled a caller-supplied fixed grid and reported the used size
  through out-params. The pad-and-clamp behaviour is gone: a 50×80 level now
  round-trips through disk unchanged. The JSON loader trusts `rows_data` over the
  declared `rows`/`cols`, since the array is the actual content and the numbers
  are a summary a hand-edited file can leave stale.
- **`mapGet()` reads out-of-bounds coordinates as `TILE_WALL`.** Every
  neighbourhood scan — smoothing, all three searches, the door carver — sees a
  world closed at its edges without bounds-checking each read.
- **The pathfinder uses the shared `isPassable()`.** Upstream tested
  `grid[r][c] != '#'` locally, which would have routed through water and trees —
  paths the player cannot walk. The engine's collision detection and the
  pathfinder now cannot disagree about what blocks.
- **The pathfinder's priority queue is a binary min-heap.** The imported
  `pqueue_pop` scanned the whole array to find the minimum (O(n) per pop, O(n²)
  over a search). Invisible at 16×40; not at the 4,000 cells an 80×50 level has.
- **`include/` holds only this project's headers.** It had contained two entire
  imported project trees complete with `.idea/`, `cmake-build-debug/`, compiled
  binaries and their own build files; both are removed.
- **Editor menu grew to 20 entries**, and load operations now swap the map rather
  than overwriting it in place, since a loaded map may be a different size.

### Fixed

- **`TILE_WALL` name collision between `bsp_grid.h` and `grid.h`.** The imported
  header declared `typedef enum { TILE_WALL = 0, ... } bsp_tile_t` while `grid.h`
  has `#define TILE_WALL '#'`, so the preprocessor rewrote the enumerator to
  `'#' = 0` — a syntax error the moment both headers reached one translation
  unit. Resolved by renaming to `BSP_TILE_WALL` etc., not by ordering includes.
- **Recursive flood fill in the BSP connectivity check.** It nested one call
  frame per open cell — roughly 4,000 deep on an 80×50 level, growing with the
  map. Now iterative with an explicit stack. Latent upstream; it would have
  become a real crash precisely as M2 made large maps useful.
- **Time-based seeding in the BSP generator.** Upstream fell back to
  `time(NULL)` when the seed was 0, making levels irreproducible. Seed 0 is now
  just a seed; re-running one reproduces the level byte for byte, matching the
  determinism rule `generateTerrain()` already followed.
- **Unbounded allocation from file headers.** Now that dimensions come from the
  file rather than a compile-time constant, a `MAX_DIM` limit rejects implausible
  headers instead of passing them to `malloc`.

## Earlier unreleased work

### Changed
- **Project direction is now self-directed.** `README.md` and `TODO.md` no longer
  track an external course syllabus. The roadmap is reorganized from
  topic-ordered "phases" into capability-ordered **milestones (M1–M6)** sequenced
  by what unblocks what, and the README's week-by-week concept table is replaced
  by a **Design Notes** section recording actual engineering decisions and their
  tradeoffs. Two consequences of the change worth calling out:
  - *Structs and dynamic memory are now one milestone (M2), not two.* Splitting
    them meant converting the grid to `Tile[][]` and then immediately converting
    it again to a heap type, throwing away the first conversion. M2 goes straight
    to a runtime-sized row-major `Map` and is the gate on everything after it.
  - *Swapping the terrain hash for `srand`/`rand` is now formally rejected*, with
    reasoning recorded in a **Rejected** section. The hand-rolled hash is
    deterministic across platforms, stateless, and position-independent; `rand()`
    is none of those. It was on the roadmap as a topic to practice, not as an
    improvement to the program.
- Deferred items (ncurses, the untested `_WIN32` input path) now carry explicit
  adoption or removal criteria instead of open-ended "later" status.

### Fixed
- **Stale CMake cache after the project moved.** `build/` had been configured at
  `~/idk/c/projects/csoup`, so CMake refused to reconfigure from the current
  location with *"the source ... does not match the source used to generate
  cache."* The build directory is generated output and git-ignored; regenerating
  it (`rm -rf build && cmake -S . -B build`) restores a clean build of both
  targets with no warnings. `BUILD.md` troubleshooting updated to reflect the
  move history.
- **`src/main.c` did not compile.** The old `main()` referenced undeclared
  variables (`x`, `y`) and constants that never existed (`GRID_TILE_WALL`,
  `GRID_TILE_FLOOR`), while the function definitions below used a *different*,
  also-undefined set of names (`ROWS`, `COLS`, `TILE_*`). The file is now a
  working interactive editor that compiles clean with `-Wall -Wextra`.
- **Corrupted tile constants in `include/grid.h`.** `MAP_TILE_DOOR_CLOSED` and
  `MAP_TILE_STAIRS` were defined as empty char literals (`''`), which is invalid
  C. The header is now a real shared definition of the tile palette.
- **`engine.c` was never built.** `CMakeLists.txt` compiled only the broken
  `main.c`; the working real-time engine was orphaned. Both are now built.

### Added
- **`include/grid.h`** filled in as the single source of truth: grid dimensions
  (`ROWS`, `COLS`), the tile palette (`TILE_GRASS/WALL/WATER/TREE/MARKER`), and
  prototypes for every grid operation.
- **`src/grid.c`** — the map operations (render, fill, border, checkerboard,
  seeded terrain, count/replace/find, cellular-automaton smoothing) extracted
  from the old single file into a reusable module.
- **Second build target.** `CMakeLists.txt` now produces `mapedit`
  (`main.c` + `grid.c`) and `engine` (`engine.c`), with `-Wall -Wextra` enabled
  and a default `Debug` build type.
- **Robust editor input.** `readInt`/`readTile` validate input, re-prompt on
  non-numeric entries, flush the input line, and treat EOF as "quit" so scripted
  or malformed input can't spin the menu loop forever.
- **Engine HUD.** The real-time engine now prints a controls/position line under
  each frame.
- **Sample level.** `maps/level_test.json` (previously empty) now contains a
  valid example level documenting the intended Phase 4 file format.
- **Docs.** `README.md` rewritten to match the actual two-tool project; new
  `CHANGELOG.md` and `TODO.md`.
- **Campus / building tiles.** New palette entries in `grid.h`: door (`+`),
  stairs up (`<`) / down (`>`), elevator (`E`), and a `TILE_FLOOR` alias for the
  indoor `.`. A single `TILE_TABLE` in `grid.c` now drives the legend and two new
  shared helpers, `isPassable()` and `tileName()`, so "what blocks the player"
  and "what is this tile called" are each defined exactly once.
- **Collision detection (`engine.c`).** The engine loads a real map and blocks
  movement into any non-passable tile (walls, water, trees); floor, doors,
  stairs and the elevator are walkable. The HUD names the tile underfoot, which
  makes stairwells and elevators legible while walking.
- **Level file I/O (`src/level.c` + `include/level.h`, TODO Phase 4).**
  `mapSaveText`/`mapLoadText` (a `ROWS COLS` header plus tile rows) and
  `mapSaveJson`/`mapLoadJson` (via vendored `cJSON`, matching the
  `maps/level_test.json` shape), plus `mapLoadAuto` which dispatches on the file
  extension. Loaders pad smaller maps with floor and clamp larger ones to the
  fixed grid, reporting the used size.
- **Shared raw-terminal input (`src/term.c` + `include/term.h`).** The terminal
  plumbing that lived inside `engine.c` (`linux_kbhit`/`get_input`) is now a
  reusable module supporting both non-blocking (game loop) and blocking (cursor
  editor) reads, with a clean EOF sentinel so piped input can't spin the loop.
- **Interactive cursor editor (`mapedit` option 14).** Move a cursor with
  WASD/arrow keys, stamp a tile by pressing its symbol, `x` to erase, `o` to
  quick-save. The cursor cell is drawn in reverse video over the tile beneath it.
- **Save/load in the editor.** Menu options 15–18 save and load maps as text or
  JSON to any path; option 13 places the player marker.
- **`engine [map-file]`.** The engine now takes an optional map path on the
  command line and defaults to `maps/campus.json`, unifying the two tools: edit
  a level in `mapedit`, then walk it in `engine`.
- **Sample building.** `maps/campus.json` — a 16×40 floor plan with rooms off a
  central corridor, doored rooms, a stairwell (up/down) beside an elevator, and a
  small courtyard — a starting point for modelling a campus layout.

### Changed
- **Project renamed** from `2d_ascii_map_editor` to `csoup` in
  `CMakeLists.txt` (the two-tool scope). Include guards use the `CSOUP_` prefix.
- **Shared palette in the engine.** `engine.c` now draws walls and the player
  with `TILE_WALL` / `TILE_MARKER` from `grid.h` instead of hard-coded literals,
  so both tools stay in sync.
- **Grid size** standardized to 16×40 (was an inconsistent mix of 9×9 in the
  header and undefined `ROWS`/`COLS` in the code).

## [0.1.0] — 2026-06-16

Initial scaffolding: single-file map-editor prototype, empty `grid.h` stub,
vendored `cJSON`, and a standalone real-time engine experiment.
