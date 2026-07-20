//
// engine.c — csoup's minimal real-time ASCII game engine with collision.
//
// Loads a map produced by the editor (mapedit) and lets you walk around
// it in real time. Movement is blocked by any non-passable tile — walls,
// water, trees — while floor, doors, stairs and the elevator are walkable.
// This is the "player" half of the project; main.c is the map "editor"
// half, and both share the tile palette and rules in include/grid.h.
//
// Usage:  engine [map-file]
//   With no argument it loads maps/campus.json; pass a path to walk any
//   .txt or .json map you saved from the editor. That is the unification
//   the roadmap asked for: edit a level, then play it.
//
//   WASD / arrow keys to move, ESC or q to quit.
//
// Created by cypheraxis. Rewritten to load real maps and do collision
// detection on 2026-07-15. Retargeted at the runtime-sized Map on
// 2026-07-19, so it now walks maps of any size, not just 16x40.
//

#include <stdio.h>
#include <string.h>

#include "grid.h"    // shared tile palette + isPassable()/tileName()
#include "level.h"   // mapLoadAuto()
#include "term.h"    // shared raw-terminal input

// Engine configuration
#define TARGET_FPS 30
#define FRAME_DELAY_MS (1000 / TARGET_FPS)
#define DEFAULT_MAP "maps/campus.json"

// Global engine state
static Map *world = NULL;        // the map being walked (walls, doors, ...)
static int player_r = 1;         // player row / col within the world
static int player_c = 1;
static int is_running = 1;

// Load the world map, or fall back to a simple walled arena if the file
// is missing so the engine is always playable. Then place the player on
// the map's '@' marker (if any), leaving floor underneath it.
// Returns 0 on success, non-zero if even the fallback could not be built.
static int load_world(const char *path) {
    world = mapLoadAuto(path);
    if (!world) {
        fprintf(stderr, "Falling back to an empty walled arena.\n");
        world = map_create(DEFAULT_ROWS, DEFAULT_COLS);
        if (!world) {
            fprintf(stderr, "engine: out of memory.\n");
            return 1;
        }
        clearMap(world, TILE_FLOOR);
        drawBorder(world, TILE_WALL);
    }

    int idx = findFirstTile(world, TILE_MARKER);
    if (idx >= 0) {
        player_r = idx / world->cols;
        player_c = idx % world->cols;
        mapSet(world, player_r, player_c, TILE_FLOOR);  // stand on floor
        return 0;
    }

    // No marker in the file: drop the player on the first walkable tile.
    for (int r = 0; r < world->rows; r++) {
        for (int c = 0; c < world->cols; c++) {
            if (isPassable(mapGet(world, r, c))) {
                player_r = r;
                player_c = c;
                return 0;
            }
        }
    }
    return 0;
}

// Draw the world plus the player, redrawing over the previous frame in
// place (no clear-screen) so the display doesn't flicker.
static void render_frame(void) {
    termHome();
    for (int r = 0; r < world->rows; r++) {
        for (int c = 0; c < world->cols; c++) {
            if (r == player_r && c == player_c) {
                putchar(TILE_MARKER);
            } else {
                putchar(mapGet(world, r, c));
            }
        }
        putchar('\n');
    }

    // Heads-up display: controls, position, and — handy for stairs and
    // elevators — the name of the tile the player is standing on.
    printf("WASD/arrows move | ESC quits | pos (%2d,%2d) | on: %-12s\n",
           player_r, player_c, tileName(mapGet(world, player_r, player_c)));
    fflush(stdout);
}

// Try to move the player by (dr, dc). Collision detection: the move only
// happens if the destination is in bounds AND passable; otherwise the
// player stays put and bumps into the wall.
static void try_move(int dr, int dc) {
    int nr = player_r + dr;
    int nc = player_c + dc;
    if (isInBounds(world, nr, nc) && isPassable(mapGet(world, nr, nc))) {
        player_r = nr;
        player_c = nc;
    }
}

// Translate a keystroke into an action. Handles WASD and the arrow keys,
// which arrive as the three-byte escape sequence ESC '[' {A,B,C,D}.
static void process_input(int key) {
    switch (key) {
        case 'w': case 'W': try_move(-1,  0); break;
        case 's': case 'S': try_move( 1,  0); break;
        case 'a': case 'A': try_move( 0, -1); break;
        case 'd': case 'D': try_move( 0,  1); break;
        case 'q': case 'Q': is_running = 0;   break;
        case 27: {   // ESC — could be a bare ESC or an arrow-key sequence
            int b = termGetch();
            if (b != '[') {
                is_running = 0;      // bare ESC: quit
                break;
            }
            switch (termGetch()) {
                case 'A': try_move(-1,  0); break;  // up
                case 'B': try_move( 1,  0); break;  // down
                case 'C': try_move( 0,  1); break;  // right
                case 'D': try_move( 0, -1); break;  // left
            }
            break;
        }
    }
}

int main(int argc, char **argv) {
    const char *path = (argc > 1) ? argv[1] : DEFAULT_MAP;
    if (load_world(path) != 0) {
        return 1;
    }

    termRawOn(1);          // non-blocking input for the game loop
    termHideCursor();
    printf("\033[2J");     // one initial clear; frames redraw in place

    while (is_running) {
        int key = termGetch();
        if (key == TERM_EOF) {
            is_running = 0;             /* input closed — stop cleanly */
        } else if (key != TERM_NO_KEY) {
            process_input(key);
        }
        render_frame();
        termSleepMs(FRAME_DELAY_MS);
    }

    termShowCursor();
    termRawOff();
    map_destroy(world);
    printf("\nGame engine terminated. Thanks for walking the map!\n");
    return 0;
}
