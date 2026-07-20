# csoup map file formats

Two formats, both handled by `src/level.c`. `mapLoadAuto()` picks between them
on the file extension (`.json` → JSON, anything else → text), which is what lets
`engine [map-file]` accept either without the caller caring.

Since M2 the loaders **size the map from the file**. They allocate a `Map` of
exactly the dimensions the file describes and return it, rather than copying into
a fixed grid and clamping the overflow. A 50×80 level round-trips unchanged.

## Plain text (`.txt`)

```
# optional name comment
16 40
########################################
#......................................#
#..TTT.................................#
########################################
```

- Lines beginning with `#` **before the header** are comments and are skipped.
  (Inside the grid, `#` is just a wall — the distinction is positional.)
- The first non-comment line is the header: `ROWS COLS`, whitespace-separated.
- Then one line per row, one character per tile, using the palette below.
- Trailing `\r` is stripped, so files saved on Windows load on POSIX.
- Rows shorter than `COLS`, or a file that ends early, are padded with floor.
  Characters past `COLS` are ignored.

## JSON (`.json`)

```json
{
  "name": "campus",
  "rows": 16,
  "cols": 40,
  "legend": {
    ".": "grass / floor",
    "#": "wall",
    "~": "water"
  },
  "rows_data": [
    "########################################",
    "#......................................#"
  ]
}
```

| Field | Type | Required | Meaning |
|-------|------|----------|---------|
| `name` | string | no | Free-text label. Written on save, ignored on load. |
| `rows` | number | no | Row count. Written on save; see below. |
| `cols` | number | no | Column count. Written on save; see below. |
| `legend` | object | no | Symbol → human name, so the file is self-describing. Written from the shared `TILE_TABLE`; ignored on load. |
| `rows_data` | array of strings | **yes** | The grid, one string per row. |

**The loader trusts `rows_data` over `rows`/`cols`.** Height is the array length
and width is the longest row present. The two numbers are a summary that a
hand-edited file can easily leave stale, while the array is the actual content —
so if they disagree, the content wins rather than the map being silently
truncated to a wrong header.

`legend` is written on save but not consulted on load: the palette in
`include/grid.h` is the single source of truth for what a symbol means, and a
file cannot redefine it. It exists so a human opening the file can read it.

## The tile palette

Defined once in `include/grid.h`, with the table itself in `src/grid.c`.
"Walkable" is exactly what `isPassable()` returns — the same rule the engine's
collision detection and all three pathfinding searches consult.

| Char | Constant | Meaning | Walkable |
|------|----------|---------|----------|
| `.` | `TILE_GRASS` / `TILE_FLOOR` | Open ground / indoor floor | yes |
| `#` | `TILE_WALL` | Wall / mountain | **no** |
| `~` | `TILE_WATER` | Water | **no** |
| `T` | `TILE_TREE` | Tree / obstacle | **no** |
| `+` | `TILE_DOOR` | Door / doorway | yes |
| `<` | `TILE_STAIRS_UP` | Stairs up | yes |
| `>` | `TILE_STAIRS_DOWN` | Stairs down | yes |
| `E` | `TILE_ELEVATOR` | Elevator | yes |
| `@` | `TILE_MARKER` | Player spawn / marker | yes |

Unrecognised symbols load fine and are treated as **passable**, so a map
decorated with characters outside the palette doesn't trap the player. Only
tiles explicitly marked solid block movement.

`@` is a spawn marker rather than terrain: on load the engine moves the player
there and replaces the tile with floor, so the player is standing *on* floor
rather than on a `@`. A map with no `@` spawns the player on the first walkable
tile in row-major order.

## Limits

Dimensions above `MAX_DIM` (4096) in either axis are rejected. Now that a file's
header drives an allocation, an implausible one should be refused rather than
handed to `malloc`.

## Sample files

| File | What it shows |
|------|---------------|
| `maps/campus.json` | Hand-authored 16×40 indoor floor plan — rooms off a corridor, doors, stairwell, elevator. |
| `maps/bsp_demo.json` | 30×70 BSP-generated dungeon. Larger than the old fixed 16×40 grid could express, which is the point. |
| `maps/level_test.json` | Minimal example of the JSON shape. |

`maps/data.txt` is **not a map** — it is a two-line leftover from an early
file-reading exercise ("Hello, this is line 1."). It has no header and will fail
to load. It is kept only because deleting other people's scratch files is rude;
ignore it.
