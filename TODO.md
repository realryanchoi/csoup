# TODO / Roadmap

The plan for csoup, ordered by **what unblocks what**. Milestones are sized by
capability delivered, not by difficulty or by any external schedule — a milestone
is done when the engine can do something it could not do before.

Two standing rules for this roadmap:

1. **No feature is deferred for being "advanced."** If the design needs a heap
   grid, a function pointer, or a hash table, it gets one. Things are deferred
   only against a written criterion for when they'd earn their place — see
   *Deferred* at the bottom.
2. **Simple is allowed to win.** Where the straightforward approach is genuinely
   the better engineering choice, it stays, and the reasoning goes in the README
   design notes. Complexity has to justify itself.

---

## M1 — Foundation `[DONE]`

The shared core both tools stand on.

- [x] 2-D grid with a documented parameter convention (a fixed
      `char map[ROWS][COLS]` at the time; superseded by the `Map` type in M2)
- [x] `do/while` menu loop with validated input that rejects non-numeric entries
      and treats EOF as quit
- [x] render, set-tile, fill-rect, border, checkerboard, clear
- [x] deterministic seeded terrain generation (integer hash, no global RNG state)
- [x] count / replace / find-first tile
- [x] cellular-automaton smoothing pass
- [x] single `TILE_TABLE` driving the legend, `isPassable()`, and `tileName()`
- [x] campus tiles — door (`+`), stairs (`<` `>`), elevator (`E`) — all walkable
- [x] text level I/O — `mapSaveText` / `mapLoadText` with a `ROWS COLS` header
- [x] JSON level I/O via vendored `cJSON`, plus `mapLoadAuto` dispatching on
      file extension
- [x] round-trip verified: campus map text ↔ JSON, byte-identical `rows_data`
- [x] shared raw-terminal module (`term.c`) with blocking and non-blocking reads
- [x] collision detection in the engine, consulting the one shared
      `isPassable()` rule
- [x] interactive WASD cursor editor (menu option 14)
- [x] the two tools unified — `engine [map-file]` walks anything `mapedit` saves
- [x] compiles clean under `-Wall -Wextra`

---

## M2 — Runtime-sized grids `[DONE]`

**The gating milestone.** Everything below it wants maps bigger than 16×40, and
none of it can be built honestly against a compile-time array. This is one
milestone, not two — separating "structs" from "pointers" would mean converting
the grid twice, and the second conversion would throw away the first.

- [x] `typedef struct { int rows, cols; Tile *cells; } Map;` — one allocation,
      row-major, indexed `cells[row * cols + col]`
- [x] `Map *map_create(int rows, int cols)` / `void map_destroy(Map *m)`
- [x] `struct Tile { char symbol; }` to start — keep it one byte until M5 proves
      a second field is needed, so the in-memory layout still matches the on-disk
      format
- [x] convert `renderMap`, `setTile`, `isInBounds`, `fillRect`, and the rest to
      take `Map *`
- [x] convert the level I/O to read dimensions from the file instead of clamping
      and padding to fixed `ROWS`/`COLS` — the loaders now return a `Map *` sized
      to the file, or `NULL` on failure
- [x] drop the pad/clamp behaviour from the loaders once maps can be any size
- [x] engine and editor both allocate at startup and free on exit — verified
      under `-fsanitize=address,undefined` across generate → save → load → path
      → walk; no leaks and no sanitizer diagnostics
- [x] keep `ROWS`/`COLS` only as *default* dimensions, not as the grid's shape —
      renamed `DEFAULT_ROWS` / `DEFAULT_COLS` so the distinction is unmissable

**Two additions that weren't on the list**, both of which paid for themselves
immediately in M3/M4:

- `mapGet()` returns `TILE_WALL` out of bounds. Neighbourhood scans — the
  smoothing pass, all three searches, the door carver — read a closed world at
  the edges without bounds-checking every read.
- A `MAX_DIM` sanity limit in the loaders, so a corrupt or hostile dimension
  header can't ask for an absurd allocation now that dimensions come from the
  file rather than from a compile-time constant.

**Why row-major single allocation over `Tile **`:** one `malloc`/`free` pair
instead of `rows + 1`, contiguous memory so a whole map is one `fwrite` and one
cache-friendly scan, and no partial-failure cleanup path. `Tile **` buys nothing
here except `m[y][x]` syntax.

---

## M3 — Procedural generation (BSP) `[DONE]`

The generator arrived complete and stayed that way: BSP splits, room carving,
corridor connection, flood-fill connectivity verification, and auto-placed exits.
It now lives at `src/bsp_grid.c` + `include/bsp_grid.h` behind
`bspConfigDefault` / `bspGenerate` / `bspGridFree`, plus a `bspGenerateMap()`
that paints the result straight onto a csoup `Map`.

~~**Blocked on M2**~~ — unblocked and landed on 2026-07-19.

- [x] **Resolve the `TILE_WALL` name collision first.** `bsp_grid.h` declared
      `typedef enum { TILE_WALL = 0, TILE_FLOOR = 1, TILE_EXIT = 2 } bsp_tile_t;`
      while `grid.h` has `#define TILE_WALL '#'`. The preprocessor rewrote the
      enumerator to `'#' = 0`, a syntax error the moment both headers reached the
      same translation unit. Fixed by renaming to `BSP_TILE_WALL` etc., **not**
      by controlling include order.
- [x] move `bsp_grid/` out of `include/` into `src/bsp_grid.c` +
      `include/bsp_grid.h` (see *Housekeeping*)
- [x] map the tile enum onto the csoup palette: wall → `TILE_WALL`, floor →
      `TILE_FLOOR`, exit → `TILE_STAIRS_DOWN`; carve `TILE_DOOR` at
      room/corridor junctions
- [x] add it to `ENGINE_SOURCES` in `CMakeLists.txt`
- [x] new `mapedit` menu entry (**19**): generate a BSP level, with prompts for
      size, seed, and minimum room size
- [x] verify generated maps are fully connected — checked by flood fill across
      25 seeds (every passable tile reachable from the spawn), and by walking one
      in `engine`
- [x] replace its time-based default seeding with an explicit seed so generated
      maps are reproducible, matching the determinism rule the terrain hash
      follows. Seed `0` is now just a seed, not a request for `time(NULL)`;
      re-running a seed reproduces the level byte for byte.

**One more fix that wasn't on the list:** the flood-fill connectivity check was
recursive, nesting one call frame per open cell — roughly 4,000 frames deep on an
80×50 level, and growing with the map. It is now iterative with an explicit
stack. This was latent upstream and would have become a real crash exactly as
maps got big, which is to say exactly when M2 made them useful.

**Door carving, since the rule isn't obvious:** a corridor reaches a room by
cutting through the room's one-tile wall ring, so any floor tile *on* that ring
is where a corridor punched through. It becomes a `+` only if it has floor on
both sides along exactly one axis — a genuine through-passage. Open on both axes
is a junction, which reads better without a door; open on neither is a corner the
corridor merely runs alongside.

---

## M4 — Pathfinding (A*) `[DONE]`

**The a-star project was a stub, and stayed one.** `free_grid()` and
`print_grid()` had empty bodies, `main()` had a `// Run A* algorithm...` comment
where the algorithm should have been, and A* existed only as `astar.pseudo`.
Nothing was imported from it; its prose is kept in `docs/imported/`.

The real asset was `greedy-bfs.c` — a working, heavily commented BFS **and**
greedy-BFS over `char grid[ROWS][COLS + 1]`, with a priority queue and a
Manhattan `heuristic()` already written. A* was a short step from it: greedy BFS
prioritizes on `h` alone; A* prioritizes on `g + h`.

- [x] port `greedy-bfs.c` to `src/pathfind.c` + `include/pathfind.h`, retargeted
      at the M2 `Map *` type
- [x] replace its local `passable()` with the shared `isPassable()` — otherwise
      the pathfinder will happily route through water the player cannot cross.
      Regression-tested: a map split by a water column returns "no path", and
      starts routing only once a `+` door is placed in the barrier.
- [x] add `g_cost` tracking and switch the priority to `g + h` — this is A*
- [x] replace the linear-scan `pqueue_pop` (O(n) per pop) with a binary heap;
      fine at 16×40, not fine at 80×50
- [x] `int findPath(const Map *m, Point start, Point goal, Point path[])`
      returning path length, or `-1` when unreachable — plus a `findPathEx()`
      taking the algorithm and returning an exploration count, which is what
      makes the three-way comparison legible
- [x] keep BFS and greedy BFS alongside A* — having all three makes the cost of
      the heuristic visible, and BFS is the correctness oracle for A* on
      unweighted grids
- [x] `mapedit` command (**20**): pick two tiles, render the path — all three
      searches run and print side by side
- [x] verify A* returns the same path *length* as BFS on unweighted maps

**The comparison, on a generated 24×60 level, start to far corner:**

| Algorithm | Steps | Cells explored |
|-----------|-------|----------------|
| BFS | 72 | 585 |
| Greedy BFS | 78 | 439 |
| A* | 72 | 447 |

Which is the whole argument for keeping all three: greedy BFS explores least and
pays for it with a 6-step detour, A* matches BFS's optimal 72 while looking at
roughly a quarter fewer cells, and BFS proves the other two honest.

**One API decision worth recording:** the three algorithms are one function, not
three. They differ only in which frontier cell they expand next — oldest (FIFO),
lowest `h`, or lowest `g + h`. Writing them separately would have triplicated the
neighbour scan and the path reconstruction, and let the three drift apart; the
side-by-side comparison is only meaningful if everything except the ordering
policy is provably identical.

---

## M5 — Entities & AI

The point at which the engine stops being a map viewer.

- [ ] `struct Entity { int row, col; char glyph; }` and an entity list on the map
- [ ] render entities over terrain, restoring the tile underneath on move
- [ ] a monster that recomputes a path to the player with M4 and steps along it
- [ ] entity-vs-entity collision, not just entity-vs-terrain
- [ ] **revisit `struct Tile` here** — this is where per-cell state (occupancy,
      visited, lighting) may genuinely earn a second field. Add it when this
      milestone proves the need, not before.
- [ ] field-of-view / line-of-sight so monsters only path when they can see you

---

## M6 — Test harness

- [ ] keep `grid.c` free of I/O so it can be exercised headless
- [ ] `ctest` smoke test: generate → save → load → assert round-trip identity
- [ ] pathfinding tests on hand-written maps with known answers, including the
      unreachable case
- [ ] a scripted-input test for the `mapedit` menu loop
- [ ] wire `-fsanitize=address,undefined` into a debug build preset

---

## Rejected

Kept here so the reasoning isn't relitigated.

- **~~Replace the terrain hash with `srand(seed)` + `rand() % 100`.~~**
  Rejected — this is a downgrade. `rand()` is implementation-defined, so the same
  seed produces different maps on different platforms and libc versions, and it
  introduces global RNG state that unrelated code can perturb. The existing hash
  is deterministic, stateless, and position-independent (any cell can be sampled
  without generating its neighbours). Reasoning recorded in the README design
  notes.

---

## Deferred — with criteria

Not "not yet allowed." Not yet *worth it*, against stated conditions.

### ncurses

**Decision (2026-07-15, reaffirmed 2026-07-19): not yet.** The hand-rolled `term`
module already covers raw mode, blocking and non-blocking input, cursor control,
and flicker-free redraw. ncurses would also *reduce* portability: the `_WIN32`
path uses `conio.h` and the Win32 console API, whereas ncurses isn't on Windows
(PDCurses per platform instead). Today the only dependency is vendored cJSON.

Adopt when **any** of these lands:

- [ ] **Color** beyond the one reverse-video trick — `init_pair` / attributes
- [ ] **Arrow / function keys** decoded reliably — they currently arrive as
      multi-byte ANSI escapes that `termGetch()` would have to parse by hand
- [ ] **Multiple regions** — status bar, menus, or a map viewport as separate
      windows rather than one full-frame redraw
- [ ] **Terminal resize** (`SIGWINCH`) and capability detection via terminfo
- [ ] **Mouse input**
- [ ] **Scrolling viewport** — becomes likely once M2/M3 produce maps larger than
      one screen, which may well be what triggers this

If adopted, keep it **behind the existing `term.h` interface** so the swap stays
contained to `term.c`.

### Windows input path

- [ ] The `_WIN32` branch in `term.c` is written but **untested**. Either verify
      it on a real Windows terminal or delete it — untested platform code that
      claims support is worse than no claim. Decide by M6.

---

## Housekeeping

- [x] `.gitignore` for build output, IDE folders, and scratch maps
- [x] **Relocate the imported projects out of `include/`.** `include/` is for
      this project's public headers; it had held two entire project trees
      complete with `.idea/`, `cmake-build-debug/`, compiled binaries, and their
      own build files. Now the layout is `src/bsp_grid.c` + `include/bsp_grid.h`
      and `src/pathfind.c` + `include/pathfind.h`, and the upstream trees are
      deleted. Their prose — the BFS/greedy lesson, `astar.pseudo`, the a-star
      README — is kept in `docs/imported/`, since none of it was carried over
      verbatim and the code cannot reconstruct it.
- [ ] unit-testable split: keep `grid.c` free of I/O (also tracked in M6)
- [x] document the map JSON schema — see `docs/map-format.md`
