# TODO / Roadmap

The project grows in phases, each unlocked by a new course topic. Checked items
are done; the rest are the plan.

## Phase 1 — Core editor `[DONE]`
_Weeks 1–5 · `src/main.c` + `src/grid.c` + `include/grid.h`_

- [x] 2-D `char map[ROWS][COLS]` grid
- [x] `do/while` menu loop with validated `scanf` input
- [x] render, set-tile, fill-rect, border, checkerboard
- [x] seeded (deterministic, `stdlib`-free) terrain generation
- [x] count / replace / find-first tile
- [x] cellular-automaton smoothing pass
- [x] shared tile palette + dimensions in a header
- [x] compiles clean under `-Wall -Wextra`

## Phase 2 — Structs `[NEXT]`
_Week 7_

- [ ] `struct Tile { char symbol; int passable; }`
- [ ] `struct Player { int row; int col; }`
- [ ] change the grid from `char[][]` to `Tile[][]`
- [ ] update `renderMap`, `setTile`, `isInBounds` for the new type
- [ ] editor command to place the player and query passability

## Phase 3 — Pointers & dynamic memory
_Weeks 8–9_

- [ ] `Tile **map_create(int rows, int cols)`
- [ ] `void map_destroy(Tile **map, int rows)`
- [ ] pass the map by pointer to mutating functions
- [ ] runtime-sized maps (dimensions not known at compile time)
- [ ] note *why* `char map[][COLS]` works for stack arrays but not `Tile **`

## Phase 4 — File I/O `[DONE]`
_Week 10 · `src/level.c` + `include/level.h`_

- [x] `mapSaveText(...)` — write a `ROWS COLS` header + tile rows to a `.txt`
- [x] `mapLoadText(...)` — read the header for dimensions, then fill (padding
      smaller maps with floor, clamping larger ones)
- [x] round-trip test (campus map: text ↔ JSON, byte-identical `rows_data`)
- [x] JSON save/load using the bundled `vendor/cJSON`, reading/writing the
      `maps/level_test.json` shape (name, rows, cols, legend, rows_data)
- [x] `mapLoadAuto(...)` — pick text vs JSON by file extension

## Phase 5 — Standard library
_Week 11_

- [ ] replace the hand-rolled terrain hash with `srand(seed)` + `rand() % 100`
- [x] named tile palette via a string table (`TILE_TABLE` in `grid.c` — drives
      the legend, `isPassable()`, and `tileName()` from one place)
- [ ] `strcmp`-based tile lookup by name ("grass", "wall", ...)

## Campus / building tiles `[DONE]`
_Extra tile types so the maps can model an indoor floor plan._

- [x] doors (`+`), stairs up (`<`) / down (`>`), elevator (`E`), walls (`#`),
      floor (`.`) — all walkable except walls
- [x] `isPassable()` / `tileName()` shared by the engine and editor
- [x] `maps/campus.json` — a sample building (rooms, corridor, stairwell,
      elevator, courtyard) to walk in the engine

## Stretch goals

- [x] **Load an edited map into the engine** — `mapedit` writes a level, `engine`
      loads and lets you walk it (unifies the two tools). `engine [map-file]`
      loads any `.txt`/`.json` map; defaults to `maps/campus.json`.
- [x] **Collision detection** — movement into non-passable tiles is blocked
      (`isPassable()` in `try_move()`); the HUD names the tile underfoot.
- [x] **Interactive cursor editing** — menu option 14: move a cursor with
      WASD/arrows in `mapedit`, press a tile symbol to stamp it, `o` to save.
      Reuses the shared raw-terminal input in `term.c`.
- [ ] **A\* pathfinding** — integrate the sibling `a-star` project: pick two
      tiles and render the path.
- [ ] **Windows testing** — the engine has a `_WIN32` input path that is untested;
      verify or drop it.
- [ ] **Use Binary Space Partitioning (BPS) algorithm to randomly generate maps**

## ncurses — deferred (revisit against the criteria below)

**Decision (2026-07-15): not yet.** The hand-rolled `term` module already covers
raw mode, blocking/non-blocking input, cursor home/hide, and flicker-free redraw,
and doing it by hand is the teaching value while the course is on terminals and
`termios`. ncurses would also *reduce* portability here: the current `_WIN32`
path uses `conio.h` + the Win32 console API, whereas ncurses isn't on Windows
(you'd swap in PDCurses per platform). Today the only dep is vendored cJSON; libc
otherwise. So: keep `term.h`/`term.c` for now.

Adopt ncurses when **any** of these lands (it earns its keep at that point):

- [ ] **Color** beyond the one reverse-video trick — `init_pair` / attributes.
- [ ] **Arrow / function keys** decoded reliably — currently they arrive as
      multi-byte ANSI escapes that `termGetch()` would have to parse by hand;
      ncurses returns `KEY_UP` etc. directly.
- [ ] **Multiple regions** — status bar, menus, or map viewport as separate
      windows/panels rather than one full-frame redraw.
- [ ] **Terminal resize** handling (`SIGWINCH`) and capability detection across
      terminals (terminfo), instead of assuming ANSI.
- [ ] **Mouse input.**

If adopted, keep it **behind the existing `term.h` interface** so the swap stays
contained to `term.c` (and the Windows story becomes PDCurses vs. ncurses there,
not scattered through the callers).

## Housekeeping / nice-to-haves

- [x] add a `.gitignore` for `build/`, `.cache/`, and IDE folders
- [ ] unit-testable split: keep `grid.c` free of I/O so it can be tested headless
- [ ] a `ctest`-driven smoke test that pipes scripted input into `mapedit`
