# Imported reference material

Prose and pseudocode kept from the two upstream projects that were folded
into csoup on 2026-07-19. The **code** from those projects now lives in
`src/` and `include/`; only the writing survives here, because it explains
*why* the algorithms work and that reasoning is worth keeping around.

| File | From | What it is |
|------|------|------------|
| `bfs-vs-greedy-bfs-LESSON.md` | `2d_pathfinding_ai/dijkstra/` | The BFS vs greedy best-first write-up that accompanied `greedy-bfs.c`, now ported to `src/pathfind.c`. |
| `astar.pseudo` | `2d_pathfinding_ai/a-star/` | A* in pseudocode. The upstream a-star project never implemented it — `free_grid()` and `print_grid()` were empty and `main()` had a `// Run A* algorithm...` comment where the algorithm should have been. `src/pathfind.c` implements it for real. |
| `a-star-README.md` | `2d_pathfinding_ai/a-star/` | Notes from that same stub project. |

Where these documents disagree with the code, **the code is right**. Three
things in particular changed on import, and the reasons are in the header
comments of `include/pathfind.h` and `include/bsp_grid.h`:

- passability now comes from the shared `isPassable()` rather than a local
  `!= '#'` test, so the pathfinder and the engine's collision detection
  cannot disagree about what blocks;
- the O(n) linear-scan priority queue became a binary min-heap;
- the fixed `char grid[ROWS][COLS + 1]` became the runtime-sized `Map`.
