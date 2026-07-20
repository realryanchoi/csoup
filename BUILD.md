# Building csoup

This project builds two terminal executables — **`mapedit`** (the map editor)
and **`engine`** (the real-time walker) — from the shared engine sources
(`grid.c`, `level.c`, `term.c`, `bsp_grid.c`, `pathfind.c`) plus the bundled
`vendor/cJSON` parser. This document covers the full build,
including prerequisites, alternatives, and troubleshooting.

For what those modules *do* and how they fit together, see
[`docs/architecture.md`](docs/architecture.md); for their APIs, see
[`docs/api.md`](docs/api.md).

## Prerequisites

| Tool | Version | Notes |
|------|---------|-------|
| **CMake** | ≥ 3.28 | Required by `CMakeLists.txt`. |
| **C compiler** | any C17 | GCC and Clang are both fine; MSVC works (the `-Wall`/`-Wextra` flags are skipped for it). |
| **Make / Ninja** | — | Whatever CMake generates for. Make is the default on Linux/macOS. |

The engine's non-blocking input targets **POSIX terminals** (raw `termios`);
there is also a Windows path (`_kbhit`/`_getch`) but it is primarily tested on
Linux/macOS. No other third-party dependencies — `cJSON` is vendored in-tree.

## Standard build (CMake)

From the project root:

```bash
cmake -S . -B build      # configure into ./build
cmake --build build      # compile both targets
```

This produces two executables in `build/`:

```bash
./build/mapedit                  # interactive map editor (menu loop)
./build/engine                   # walk maps/campus.json (ESC/q to quit)
./build/engine maps/my_map.json  # walk any .txt or .json map you saved
```

The build defaults to a **Debug** configuration (set in `CMakeLists.txt`) if you
don't pick one. For an optimized build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Both targets compile with `-Wall -Wextra`; the vendored `cJSON` is built as a
separate static library (`libcjson.a`) so third-party code doesn't inherit those
warnings.

## Quick build (no CMake)

Both tools share the grid, level-I/O, terminal, generation and pathfinding
modules and link the bundled JSON parser, so a direct `gcc`/`clang` invocation
works too:

```bash
gcc -Wall -Wextra -Iinclude -Ivendor/cJSON \
    src/main.c src/grid.c src/level.c src/term.c src/bsp_grid.c src/pathfind.c \
    vendor/cJSON/cJSON.c -o mapedit

gcc -Wall -Wextra -Iinclude -Ivendor/cJSON \
    src/engine.c src/grid.c src/level.c src/term.c src/bsp_grid.c src/pathfind.c \
    vendor/cJSON/cJSON.c -o engine
```

## Sanitizer build

The map is heap-allocated, so allocation bugs are worth checking for. Both tools
run clean under AddressSanitizer, UndefinedBehaviorSanitizer and LeakSanitizer:

```bash
gcc -Wall -Wextra -g -fsanitize=address,undefined -Iinclude -Ivendor/cJSON \
    src/main.c src/grid.c src/level.c src/term.c src/bsp_grid.c src/pathfind.c \
    vendor/cJSON/cJSON.c -o mapedit_asan
```

Exercise it with piped input — generate a level, save, reload, path across it,
and quit — and expect no sanitizer output at all:

```bash
printf '19\n26\n60\n5\n4\n20\n3\n4\n20\n50\n0\n' | ./mapedit_asan >/dev/null
```

## CLion / IDE builds

CLion drives CMake itself and writes into its own `cmake-build-*/` directory
(git-ignored). Just open the project root and let it configure. If the IDE and a
command-line build disagree, they are using different build directories — that is
expected; each is self-contained.

## Cleaning & rebuilding

The `build/`, `build_verify/`, and `cmake-build-*/` directories are all
generated output and are git-ignored. To start completely fresh:

```bash
rm -rf build && cmake -S . -B build && cmake --build build
```

## Troubleshooting

**"CMakeCache.txt directory ... is different" / "source ... does not match the
source used to generate cache"**

The `build/` directory holds a `CMakeCache.txt` that records the absolute path
the project was configured from. If the project is moved or renamed, the cached
path no longer matches and CMake refuses to reconfigure. This project has moved
twice — from `.../projects/ascii_game_engine`, then from
`~/idk/c/projects/csoup` to its current home — so the error is expected after a
relocation and does not indicate anything wrong with the source. The cache is
disposable; delete the build directory and reconfigure:

```bash
rm -rf build cmake-build-debug && cmake -S . -B build
```

**Warnings from `vendor/cJSON`** — shouldn't happen; `cJSON` is compiled as its
own library without `-Wall -Wextra`. If you see them, you're likely compiling it
into a target directly instead of linking `libcjson.a`.

**`engine` shows a garbled screen or doesn't restore the terminal** — you're on a
non-POSIX or non-interactive terminal. The engine expects an interactive TTY; run
it directly in a terminal, not through a pipe.
