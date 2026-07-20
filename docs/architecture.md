# csoup architecture

How the pieces fit together, what depends on what, and the invariants that make
the two tools agree with each other. If you're changing something structural,
read this first — several of the rules below are load-bearing in ways that
aren't obvious from any single file.

## Modules

| Module | Header | Responsibility | Depends on |
|--------|--------|----------------|------------|
| `grid.c` | `grid.h` | The `Map` type, the tile palette, and every grid operation. | — |
| `level.c` | `level.h` | Save/load to text and JSON. | `grid.h`, `cJSON.h` |
| `term.c` | `term.h` | Raw-terminal input, cursor control, sleep. | — |
| `bsp_grid.c` | `bsp_grid.h` | BSP procedural level generation. | `grid.h` |
| `pathfind.c` | `pathfind.h` | BFS, greedy best-first, A*. | `grid.h` |
| `main.c` | — | `mapedit`: the menu loop. | all of the above |
| `engine.c` | — | `engine`: the real-time walk loop. | `grid.h`, `level.h`, `term.h` |

```
                          ┌──────────┐
                          │  grid.h  │   the Map type + the tile palette
                          └────┬─────┘
             ┌─────────────┬───┴────┬──────────────┐
             │             │        │              │
        ┌────▼────┐  ┌─────▼────┐ ┌─▼──────────┐  │
        │ level.h │  │bsp_grid.h│ │ pathfind.h │  │
        └────┬────┘  └─────┬────┘ └─┬──────────┘  │
             │             │        │              │
             └──────┬──────┴────────┴──────────────┘
                    │                    ┌────────┐
        ┌───────────┴───────────┐        │ term.h │ (independent)
        │                       │        └───┬────┘
   ┌────▼─────┐          ┌──────▼────┐       │
   │  main.c  │          │ engine.c  │◄──────┘
   │ (mapedit)│          │ (engine)  │
   └──────────┘          └───────────┘
```

`grid.h` is the root of the graph and depends on nothing. That is deliberate:
it defines what a map *is*, and everything else is a consumer. `term.h` is a
sibling that depends on nothing either — it is pure platform plumbing and knows
nothing about maps.

**`engine` links `bsp_grid.c` and `pathfind.c` but does not yet call them.**
They are in the shared `ENGINE_SOURCES` list, so the linker includes them. This
is intentional groundwork for M5, where a monster will recompute a path to the
player each turn. Until then it costs a few KB of unused text and nothing else.

## The `Map` type

```c
typedef struct { char symbol; } Tile;
typedef struct { int rows, cols; Tile *cells; } Map;
```

One allocation, row-major, indexed `cells[row * cols + col]`. Created with
`map_create(rows, cols)` and released with `map_destroy()`. See the README's
design notes for why this rather than `Tile **`.

**`Tile` is one byte and stays that way** until a milestone proves a second
field earns its place. While it holds only a symbol, the in-memory layout still
matches the on-disk format, which is why the save path can write the grid
straight out. M5 (entities) is the milestone most likely to change this —
per-cell occupancy, visited flags and lighting are all candidates — and the rule
is to add the field when that milestone proves the need, not in anticipation.

## Coordinate conventions

**Everything is `(row, col)`.** Row first, from the top; column second, from the
left. This holds across the grid ops, the level format, the pathfinder's
`Point`, and the BSP generator.

The BSP generator upstream used `(x, y)` with `x` as the horizontal axis, which
is the opposite order. Rather than translate at the boundary, the whole module
was transposed on import so that there is exactly one axis order in the
codebase. A boundary translation would have worked, but it would have meant
every future reader of `bsp_grid.c` holding two conventions in their head at
once, and one silent transposition bug is worse than a one-time port cost.

Indices returned by `findFirstTile()` encode both coordinates as
`row * cols + col`; decode with `/ m->cols` and `% m->cols`.

## Load-bearing invariants

These are the rules that make the system cohere. Breaking any of them
reintroduces a class of bug rather than a single one.

### One palette, one passability rule

`TILE_TABLE` in `grid.c` is the only place a tile's symbol, name and
passability are written down. `isPassable()` and `tileName()` read from it, and
so does `printLegend()`. Adding a tile means touching one table.

**Every consumer of "can something stand here?" calls `isPassable()`** — the
engine's collision detection, the editor's feedback, and all three pathfinding
searches. This is why the pathfinder cannot route through water the player
can't cross. The imported pathfinder tested `grid[r][c] != '#'` locally, and
that one local rule would have produced paths the engine refuses to walk. If
you add a search or a movement rule, consult `isPassable()`; do not re-derive
it.

### `mapGet()` reads out of bounds as `TILE_WALL`

Out-of-range coordinates return `TILE_WALL` rather than crashing or returning a
sentinel the caller must check. Every neighbourhood scan in the codebase — the
cellular-automaton smoothing pass, all three searches, the BSP door carver —
relies on this to see a world closed at its edges without bounds-checking each
individual read.

`mapSet()` is the mirror image: out-of-bounds writes are silently dropped.
`setTile()` is the reporting variant that prints a diagnostic, and it exists
because the editor menu takes coordinates from a human who can mistype them.

### Loaders own their allocation

`mapLoadText()`, `mapLoadJson()` and `mapLoadAuto()` return a `Map *` sized to
the file, or `NULL`. They do not fill a caller-supplied grid. Callers that
replace a map must `map_destroy()` the old one — see the load cases in
`main.c`, which swap rather than overwrite precisely because a loaded map may
be a different size than the one it replaces.

This is the shape M2 forced. The old signature took a fixed grid and reported
how much of it the file actually covered, which only made sense while every map
was the same size.

### Generation is reproducible from its seed

Neither generator calls `rand()`. `generateTerrain()` hashes `(row, col, seed)`;
the BSP generator carries a local xoshiro256** state. Both give the same output
for the same seed on any platform and libc, and neither can be perturbed by
unrelated code. If you add a generator, hold to this — a level generator that
can't reproduce its own output is one you can't debug or bug-report.

## Data flow

**Editing:** `main.c` menu → `grid.c` operations mutate the `Map` in place →
`renderMap()` prints it. Save goes through `level.c`.

**Generating:** `bspGenerate()` builds a `BspGrid` in its own three-state
alphabet (wall/floor/exit) → `bspGenerateMap()` translates that onto a `Map`
using the shared palette, carves doors, and places the spawn marker → the old
`Map` is destroyed and replaced.

The two-stage shape is deliberate. `bspGenerate()` returns room rectangles and
the exit position, which the translation step discards. Anything that needs
structural knowledge of the level — spawn placement, treasure, locked doors,
M5's monster placement — wants `bspGenerate()` directly rather than the
flattened `Map`.

**Pathfinding:** `findPathEx()` reads the `Map` through `mapGet()`/`isPassable()`
and never mutates it. All three algorithms share one function body, differing
only in which frontier cell they expand next. `pathPrint()` renders a route as
an overlay without touching the map.

**Playing:** `engine.c` loads a `Map`, tracks the player position separately
from the grid, and consults `isPassable()` before each move. The player is
drawn over the terrain at render time rather than being written into the map,
so the tile underneath is never lost — which is what lets the HUD name it.

## Where the seams are

If you're extending csoup, these are the natural insertion points:

| Want to… | Touch |
|----------|-------|
| Add a tile type | `TILE_TABLE` in `grid.c` + the palette defines in `grid.h` |
| Add a generation algorithm | New module returning a `Map *`, like `bspGenerateMap()` |
| Add a search | `PathAlgo` enum + the frontier policy in `findPathEx()` |
| Add a file format | `level.c`, plus the extension dispatch in `mapLoadAuto()` |
| Swap the terminal layer | `term.c` only — the interface in `term.h` is the contract |

That last one is the point of `term.h` being a narrow interface: the deferred
ncurses decision in `TODO.md` is contained to one file precisely because
nothing above it knows how input is obtained.
