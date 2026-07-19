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
// detection on 2026-07-15.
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
static char world[ROWS][COLS];   // the map being walked (walls, doors, ...)
static int player_r = 1;         // player row / col within the world
static int player_c = 1;
static int is_running = 1;

// Load the world map, or fall back to a simple walled arena if the file
// is missing so the engine is always playable. Then place the player on
// the map's '@' marker (if any), leaving floor underneath it.
static void load_world(const char *path) {
    if (mapLoadAuto(world, path, NULL, NULL) != 0) {
        fprintf(stderr, "Falling back to an empty walled arena.\n");
        clearMap(world, TILE_FLOOR);
        drawBorder(world, TILE_WALL);
    }

    int idx = findFirstTile(world, TILE_MARKER);
    if (idx >= 0) {
        player_r = idx / COLS;
        player_c = idx % COLS;
        world[player_r][player_c] = TILE_FLOOR;  // stand on floor, not '@'
        return;
    }

    // No marker in the file: drop the player on the first walkable tile.
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            if (isPassable(world[r][c])) {
                player_r = r;
                player_c = c;
                return;
            }
        }
    }
}

// Draw the world plus the player, redrawing over the previous frame in
// place (no clear-screen) so the display doesn't flicker.
static void render_frame(void) {
    termHome();
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            if (r == player_r && c == player_c) {
                putchar(TILE_MARKER);
            } else {
                putchar(world[r][c]);
            }
        }
        putchar('\n');
    }

    // Heads-up display: controls, position, and — handy for stairs and
    // elevators — the name of the tile the player is standing on.
    printf("WASD/arrows move | ESC quits | pos (%2d,%2d) | on: %-12s\n",
           player_r, player_c, tileName(world[player_r][player_c]));
    fflush(stdout);
}

// Try to move the player by (dr, dc). Collision detection: the move only
// happens if the destination is in bounds AND passable; otherwise the
// player stays put and bumps into the wall.
static void try_move(int dr, int dc) {
    int nr = player_r + dr;
    int nc = player_c + dc;
    if (isInBounds(nr, nc) && isPassable(world[nr][nc])) {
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
    load_world(path);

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
    printf("\nGame engine terminated. Thanks for walking the map!\n");
    return 0;
}
