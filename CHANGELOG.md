# Changelog

All notable changes to this project are documented here. The format is based on
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

### Fixed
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

Initial course-project scaffolding: single-file map-editor prototype, empty
`grid.h` stub, vendored `cJSON`, and a standalone real-time engine experiment.
