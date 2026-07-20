cmake_minimum_required(VERSION 3.28)
project(csoup C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Default to a Debug build if the caller didn't pick one.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Warnings on for every target (skip MSVC, which doesn't understand -W flags).
if(NOT MSVC)
    add_compile_options(-Wall -Wextra)
endif()

# --- vendored cJSON, built once and shared by both tools --------------
# Kept in its own library so our -Wall -Wextra don't spam warnings from
# third-party code, and so the JSON map I/O links into both executables.
add_library(cjson STATIC vendor/cJSON/cJSON.c)
target_include_directories(cjson PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/vendor/cJSON)

# Shared engine sources: the grid ops, level (file) I/O, terminal input,
# procedural generation and pathfinding are used by both the editor and
# the real-time engine.
set(ENGINE_SOURCES
    src/grid.c
    src/level.c
    src/term.c
    src/bsp_grid.c
    src/pathfind.c
)

# --- mapedit: interactive menu-driven map editor ----------------------
add_executable(mapedit
    src/main.c
    ${ENGINE_SOURCES}
)
target_include_directories(mapedit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mapedit PRIVATE cjson)

# --- engine: real-time playable ASCII engine (WASD movement) ----------
add_executable(engine
    src/engine.c
    ${ENGINE_SOURCES}
)
target_include_directories(engine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(engine PRIVATE cjson)
