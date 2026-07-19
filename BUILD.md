# Building csoup

This project builds two terminal executables — **`mapedit`** (the map editor)
and **`engine`** (the real-time walker) — from the shared engine sources plus
the bundled `vendor/cJSON` parser. This document covers the full build,
including prerequisites, alternatives, and troubleshooting.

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

Both tools share the grid, level-I/O, and terminal modules and link the bundled
JSON parser, so a direct `gcc`/`clang` invocation works too:

```bash
gcc -Wall -Wextra -Iinclude -Ivendor/cJSON \
    src/main.c src/grid.c src/level.c src/term.c vendor/cJSON/cJSON.c -o mapedit

gcc -Wall -Wextra -Iinclude -Ivendor/cJSON \
    src/engine.c src/grid.c src/level.c src/term.c vendor/cJSON/cJSON.c -o engine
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
the project was configured from. If the project is moved or renamed (this project
was previously at `.../projects/ascii_game_engine`), the cached path no longer
matches and CMake refuses to reconfigure. The cache is disposable — delete the
build directory and reconfigure:

```bash
rm -rf build cmake-build-debug && cmake -S . -B build
```

**Warnings from `vendor/cJSON`** — shouldn't happen; `cJSON` is compiled as its
own library without `-Wall -Wextra`. If you see them, you're likely compiling it
into a target directly instead of linking `libcjson.a`.

**`engine` shows a garbled screen or doesn't restore the terminal** — you're on a
non-POSIX or non-interactive terminal. The engine expects an interactive TTY; run
it directly in a terminal, not through a pipe.
