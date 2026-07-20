//
// main.c — interactive 2-D ASCII map editor.
//
// A menu-driven front end over the grid operations in grid.c. Run it,
// pick a numbered action, and watch the map change. This is the
// "editor" half of the project; engine.c is the real-time "player" half.
//
// Created by cypheraxis on 2026-06-08. Rewritten into a working,
// compiling editor on 2026-07-14. Retargeted at the runtime-sized Map,
// and given BSP generation and pathfinding entries, on 2026-07-19.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "grid.h"
#include "level.h"     /* save/load maps to text + JSON      */
#include "term.h"      /* raw-mode input for the cursor editor */
#include "bsp_grid.h"  /* procedural level generation (M3)   */
#include "pathfind.h"  /* BFS / greedy BFS / A* (M4)         */

/* Default file names offered when the user just presses Enter at a
 * save/load prompt. */
#define DEFAULT_TEXT_MAP "maps/edited.txt"
#define DEFAULT_JSON_MAP "maps/edited.json"

/* ============================================================
 * FUNCTION PROTOTYPES  (definitions below main)
 * ============================================================ */
static void printMenu(void);
static int  readInt(const char *prompt);
static char readTile(const char *prompt);
static void readLine(const char *prompt, const char *fallback,
                     char *out, int size);
static void cursorEdit(Map *m);
static void generateBspLevel(Map **mp);
static void runPathfinder(const Map *m);

/* ============================================================
 * main() — the editor loop
 * ============================================================ */
int main(void) {
    Map *map = map_create(DEFAULT_ROWS, DEFAULT_COLS);
    if (!map) {
        fprintf(stderr, "mapedit: out of memory allocating the grid.\n");
        return 1;
    }

    /* Start from a clean field ringed by a wall border. */
    clearMap(map, TILE_GRASS);
    drawBorder(map, TILE_WALL);

    printf("=== 2-D ASCII Map Editor ===\n");
    printf("A %dx%d grid. Pick an action from the menu.\n",
           map->rows, map->cols);
    renderMap(map);

    int choice;
    do {
        printMenu();
        choice = readInt("Choice");

        switch (choice) {
            case 1:
                renderMap(map);
                break;
            case 2: {
                int r = readInt("  row");
                int c = readInt("  col");
                char t = readTile("  tile");
                setTile(map, r, c, t);
                renderMap(map);
                break;
            }
            case 3: {
                int r1 = readInt("  row 1");
                int c1 = readInt("  col 1");
                int r2 = readInt("  row 2");
                int c2 = readInt("  col 2");
                char t = readTile("  tile");
                fillRect(map, r1, c1, r2, c2, t);
                renderMap(map);
                break;
            }
            case 4: {
                char t = readTile("  border tile");
                drawBorder(map, t);
                renderMap(map);
                break;
            }
            case 5: {
                char a = readTile("  tile A");
                char b = readTile("  tile B");
                checkerboard(map, a, b);
                renderMap(map);
                break;
            }
            case 6: {
                int seed = readInt("  seed");
                generateTerrain(map, seed);
                renderMap(map);
                break;
            }
            case 7: {
                char t = readTile("  tile");
                printf("Count of '%c': %d\n", t, countTile(map, t));
                break;
            }
            case 8: {
                char from = readTile("  from tile");
                char to = readTile("  to tile");
                replaceTile(map, from, to);
                renderMap(map);
                break;
            }
            case 9: {
                char t = readTile("  tile");
                int idx = findFirstTile(map, t);
                if (idx < 0) {
                    printf("Tile '%c' not found.\n", t);
                } else {
                    printf("First '%c' at (row %d, col %d).\n",
                           t, idx / map->cols, idx % map->cols);
                }
                break;
            }
            case 10:
                smoothMap(map);
                renderMap(map);
                break;
            case 11:
                clearMap(map, TILE_GRASS);
                renderMap(map);
                break;
            case 12:
                printLegend();
                break;
            case 13: {
                int r = readInt("  player row");
                int c = readInt("  player col");
                setTile(map, r, c, TILE_MARKER);
                renderMap(map);
                break;
            }
            case 14:
                cursorEdit(map);
                renderMap(map);
                break;
            case 15: {
                char path[256], name[64];
                readLine("  file to save", DEFAULT_TEXT_MAP, path, sizeof(path));
                readLine("  map name", "untitled", name, sizeof(name));
                if (mapSaveText(map, path, name) == 0) {
                    printf("Saved text map to '%s'.\n", path);
                }
                break;
            }
            case 16: {
                char path[256];
                readLine("  file to load", DEFAULT_TEXT_MAP, path, sizeof(path));
                Map *loaded = mapLoadText(path);
                if (loaded) {
                    map_destroy(map);
                    map = loaded;
                    printf("Loaded '%s' (%d rows x %d cols).\n",
                           path, map->rows, map->cols);
                    renderMap(map);
                }
                break;
            }
            case 17: {
                char path[256], name[64];
                readLine("  file to save", DEFAULT_JSON_MAP, path, sizeof(path));
                readLine("  map name", "untitled", name, sizeof(name));
                if (mapSaveJson(map, path, name) == 0) {
                    printf("Saved JSON map to '%s'.\n", path);
                }
                break;
            }
            case 18: {
                char path[256];
                readLine("  file to load", DEFAULT_JSON_MAP, path, sizeof(path));
                Map *loaded = mapLoadJson(path);
                if (loaded) {
                    map_destroy(map);
                    map = loaded;
                    printf("Loaded '%s' (%d rows x %d cols).\n",
                           path, map->rows, map->cols);
                    renderMap(map);
                }
                break;
            }
            case 19:
                generateBspLevel(&map);
                break;
            case 20:
                runPathfinder(map);
                break;
            case 0:
                printf("Goodbye.\n");
                break;
            default:
                printf("Unknown choice: %d\n", choice);
                break;
        }
    } while (choice != 0);

    map_destroy(map);
    return 0;
}

/* ============================================================
 * FUNCTION DEFINITIONS
 * ============================================================ */

static void printMenu(void) {
    printf("\n----- Menu -----\n");
    printf(" 1. Render map\n");
    printf(" 2. Set one tile\n");
    printf(" 3. Fill rectangle\n");
    printf(" 4. Draw border\n");
    printf(" 5. Checkerboard pattern\n");
    printf(" 6. Generate terrain (seeded)\n");
    printf(" 7. Count a tile\n");
    printf(" 8. Replace all of one tile with another\n");
    printf(" 9. Find first occurrence of a tile\n");
    printf("10. Smooth map (cellular-automaton step)\n");
    printf("11. Clear map\n");
    printf("12. Show legend\n");
    printf("13. Place player marker\n");
    printf("14. Interactive cursor edit (WASD)\n");
    printf("15. Save map to file (text)\n");
    printf("16. Load map from file (text)\n");
    printf("17. Save map to file (JSON)\n");
    printf("18. Load map from file (JSON)\n");
    printf("19. Generate BSP dungeon (rooms + corridors)\n");
    printf("20. Find a path (BFS / greedy BFS / A*)\n");
    printf(" 0. Quit\n");
}

/* Prompt for an integer, re-prompting until scanf succeeds.
 * Discards the rest of the line so a stray token can't wedge
 * the menu into an infinite loop. */
static int readInt(const char *prompt) {
    int value;
    for (;;) {
        printf("%s: ", prompt);
        if (scanf("%d", &value) == 1) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) { /* flush line */ }
            return value;
        }
        /* Not a number — clear the offending input and try again. */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) { /* flush line */ }
        if (ch == EOF) {
            return 0;   /* treat end-of-input as "quit" */
        }
        printf("Please enter a whole number.\n");
    }
}

/* Like readInt, but an empty/invalid entry yields `fallback` — used by
 * the generator prompts where "just press Enter" should mean "default". */
static int readIntDefault(const char *prompt, int fallback) {
    char line[64];
    printf("%s [%d]: ", prompt, fallback);
    if (!fgets(line, sizeof(line), stdin)) {
        return fallback;
    }
    int value;
    if (sscanf(line, "%d", &value) != 1) {
        return fallback;
    }
    return value;
}

/* Prompt for a single tile character, skipping leading whitespace
 * (the leading space in " %c" ignores the newline left by scanf). */
static char readTile(const char *prompt) {
    char tile;
    printf("%s (e.g. %c %c %c %c %c): ",
           prompt, TILE_GRASS, TILE_WALL, TILE_WATER, TILE_TREE, TILE_MARKER);
    if (scanf(" %c", &tile) != 1) {
        tile = TILE_GRASS;   /* sensible default on EOF */
    }
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) { /* flush line */ }
    return tile;
}

/* Read a whole line of text (e.g. a file path). An empty line — the user
 * just pressing Enter — yields `fallback`, so common cases need no typing.
 * The result is always NUL-terminated and never contains the newline. */
static void readLine(const char *prompt, const char *fallback,
                     char *out, int size) {
    printf("%s [%s]: ", prompt, fallback);
    if (!fgets(out, size, stdin)) {
        /* EOF — fall back to the default. */
        snprintf(out, (size_t)size, "%s", fallback);
        return;
    }
    /* Strip the trailing newline fgets leaves in place. */
    size_t n = strlen(out);
    while (n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r')) {
        out[--n] = '\0';
    }
    if (out[0] == '\0') {
        snprintf(out, (size_t)size, "%s", fallback);
    }
}

/* ------------------------------------------------------------------
 * Menu 19 — BSP level generation.
 *
 * Replaces the current map with a freshly generated dungeon. Because the
 * generated level is runtime-sized (the default is 50x80, far larger than
 * the old fixed grid), this swaps the caller's Map* for a new one — which
 * is exactly the capability M2 existed to unlock.
 * ------------------------------------------------------------------ */
static void generateBspLevel(Map **mp) {
    int rows    = readIntDefault("  rows", 40);
    int cols    = readIntDefault("  cols", 80);
    int seed    = readIntDefault("  seed", 1);
    int minRoom = readIntDefault("  minimum room size", 4);

    BspConfig cfg = bspConfigDefault(rows, cols);
    cfg.seed          = (unsigned long long)seed;
    cfg.min_room_size = minRoom;

    Map *generated = bspGenerateMap(&cfg);
    if (!generated) {
        printf("BSP generation failed (dimensions too small, or out of "
               "memory). The map is unchanged.\n");
        return;
    }

    map_destroy(*mp);
    *mp = generated;

    printf("Generated a %dx%d BSP level (seed %d, min room %d).\n",
           generated->rows, generated->cols, seed, minRoom);
    renderMap(generated);
}

/* ------------------------------------------------------------------
 * Menu 20 — pathfinding.
 *
 * Runs all three searches between two points the user picks and prints
 * them side by side, so the cost of the heuristic is visible: BFS and A*
 * agree on path length (both optimal on an unweighted grid) while greedy
 * BFS is usually faster but can return a longer path.
 * ------------------------------------------------------------------ */
static void runPathfinder(const Map *m) {
    Point start, goal;
    start.r = readInt("  start row");
    start.c = readInt("  start col");
    goal.r  = readInt("  goal row");
    goal.c  = readInt("  goal col");

    if (!isInBounds(m, start.r, start.c) || !isInBounds(m, goal.r, goal.c)) {
        printf("Those coordinates are off the map (%dx%d).\n",
               m->rows, m->cols);
        return;
    }
    if (!isPassable(mapGet(m, start.r, start.c))) {
        printf("The start tile is a %s — nothing can stand there.\n",
               tileName(mapGet(m, start.r, start.c)));
        return;
    }
    if (!isPassable(mapGet(m, goal.r, goal.c))) {
        printf("The goal tile is a %s — nothing can stand there.\n",
               tileName(mapGet(m, goal.r, goal.c)));
        return;
    }

    /* A path can never be longer than the number of cells. */
    int cap = m->rows * m->cols;
    Point *path = malloc((size_t)cap * sizeof *path);
    if (!path) {
        printf("Out of memory.\n");
        return;
    }

    static const struct {
        PathAlgo    algo;
        const char *label;
    } RUNS[] = {
        {PATH_BFS,        "BFS (optimal)"},
        {PATH_GREEDY_BFS, "Greedy BFS (heuristic only)"},
        {PATH_ASTAR,      "A* (cost + heuristic)"},
    };

    for (size_t i = 0; i < sizeof(RUNS) / sizeof(RUNS[0]); i++) {
        PathStats stats;
        int len = findPathEx(m, start, goal, path, cap, RUNS[i].algo, &stats);
        if (len < 0) {
            printf("\n%s: no path exists (explored %d cells).\n",
                   RUNS[i].label, stats.explored);
            continue;
        }
        printf("\n%s: %d steps, explored %d cells.\n",
               RUNS[i].label, len, stats.explored);
        pathPrint(m, path, len);
    }

    free(path);
}

/* ------------------------------------------------------------------
 * Interactive cursor editor.
 *
 * Move a cursor around the map with WASD or the arrow keys and stamp a
 * tile by pressing its symbol — the same raw-terminal input the engine
 * uses, but blocking (one key at a time) instead of a running loop.
 * The cursor cell is shown in reverse video so you can see the tile
 * underneath it. Press 'o' to save straight to the default text map,
 * and 'q' (or Enter) to return to the menu.
 * ------------------------------------------------------------------ */

/* Draw the map for the editor: same headers as renderMap, but redrawn in
 * place each keypress with the cursor cell highlighted. */
static void drawEditor(const Map *m, int cr, int cc) {
    termHome();
    printf("=== Cursor editor ===  cursor (%2d,%2d)  under: %-12s     \n",
           cr, cc, tileName(mapGet(m, cr, cc)));

    printf("   ");
    for (int c = 0; c < m->cols; c++) {
        printf("%d", c % 10);
    }
    printf("\n");
    for (int r = 0; r < m->rows; r++) {
        printf("%2d|", r);
        for (int c = 0; c < m->cols; c++) {
            if (r == cr && c == cc) {
                /* \033[7m = reverse video, \033[0m = back to normal. */
                printf("\033[7m%c\033[0m", mapGet(m, r, c));
            } else {
                putchar(mapGet(m, r, c));
            }
        }
        printf("|\n");
    }

    printf("\nMove: WASD/arrows   Stamp: . # ~ T + < > E @   "
           "Erase: x   Save: o   Quit: q\n");
    fflush(stdout);
}

static void cursorEdit(Map *m) {
    int cr = 0, cc = 0;
    /* Start the cursor on an existing marker if there is one, so editing
     * a loaded level begins somewhere sensible. */
    int idx = findFirstTile(m, TILE_MARKER);
    if (idx >= 0) {
        cr = idx / m->cols;
        cc = idx % m->cols;
    }

    termRawOn(0);          /* blocking, one keystroke at a time */
    termHideCursor();
    printf("\033[2J");     /* clear once; then redraw in place  */

    int editing = 1;
    while (editing) {
        drawEditor(m, cr, cc);
        int key = termGetch();
        switch (key) {
            case 'w': case 'W': if (cr > 0)           cr--; break;
            case 's': case 'S': if (cr < m->rows - 1) cr++; break;
            case 'a': case 'A': if (cc > 0)           cc--; break;
            case 'd': case 'D': if (cc < m->cols - 1) cc++; break;

            /* Stamp a tile by pressing its palette symbol. */
            case TILE_FLOOR:       /* '.' */
            case TILE_WALL:        /* '#' */
            case TILE_WATER:       /* '~' */
            case TILE_TREE:        /* 'T' */
            case TILE_DOOR:        /* '+' */
            case TILE_STAIRS_UP:   /* '<' */
            case TILE_STAIRS_DOWN: /* '>' */
            case TILE_ELEVATOR:    /* 'E' */
            case TILE_MARKER:      /* '@' */
                mapSet(m, cr, cc, (char)key);
                break;

            case 'x': case 'X':    /* erase back to floor */
                mapSet(m, cr, cc, TILE_FLOOR);
                break;

            case 'o': case 'O': {  /* quick-save to the default text map */
                if (mapSaveText(m, DEFAULT_TEXT_MAP, "cursor-edit") == 0) {
                    printf("\nSaved to %s. Press any key.\n", DEFAULT_TEXT_MAP);
                    fflush(stdout);
                    termGetch();
                }
                break;
            }

            case 'q': case 'Q':
            case '\n': case '\r':
            case TERM_EOF:         /* input ended */
                editing = 0;
                break;

            case 27: {  /* ESC: bare = quit, or an arrow-key sequence */
                int b = termGetch();
                if (b != '[') {
                    editing = 0;
                    break;
                }
                switch (termGetch()) {
                    case 'A': if (cr > 0)           cr--; break;  /* up    */
                    case 'B': if (cr < m->rows - 1) cr++; break;  /* down  */
                    case 'C': if (cc < m->cols - 1) cc++; break;  /* right */
                    case 'D': if (cc > 0)           cc--; break;  /* left  */
                }
                break;
            }
        }
    }

    termShowCursor();
    termRawOff();
    printf("\033[2J");
    termHome();
    printf("Exited cursor editor.\n");
}
