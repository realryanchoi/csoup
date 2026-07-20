# Lesson: BFS vs Greedy BFS Pathfinding

**Course:** Introductory C Programming
**Goal:** Understand two pathfinding algorithms by reading and running real C code, then connect them to Godot's built-in navigation tools.

---

## Before You Start

Make sure you can answer these questions. If not, review them first.

- What is a 2D array in C?
- What is a `struct`?
- What is a function pointer? (optional — not used here, but helps later)
- What does FIFO mean? What does priority mean in a priority queue?

---

## Part 1 — The Problem

Imagine a tile-based game. The world is a grid. Some tiles are walls. An enemy needs to reach the player. How does it find a path?

This is **pathfinding** — one of the most fundamental problems in game AI.

```
S . . . . . # . . . . .
. . . . . . # . . . . .
. . . . . . # . . . . .
. . . . . . # . . . . .
. . . . . . # # # # # #   <-- wall forces a detour
. . . . . . . . . . . .   <-- bridge row (only crossing)
# # # # # # . . . . . .   <-- wall blocks left side
. . . . . # . . . . . .
. . . . . # . . . . . .
. . . . . # . . . . . G
```

`S` must reach `G`. The walls create bottlenecks. The algorithm must find a valid path.

---

## Part 2 — BFS: The Reliable One

**Breadth-First Search** explores cells in order of distance from the start.

Think of it as a ripple expanding outward from a stone dropped in water. Every cell at distance 1 is explored before any cell at distance 2. Every cell at distance 2 before distance 3. And so on.

### Why does BFS guarantee the shortest path?

When the ripple first reaches the goal, it has traveled the minimum number of steps to get there. Any other path to the goal would arrive later — meaning it took more steps.

### The data structure: Queue (FIFO)

BFS uses a plain queue. The cell you add first is the cell you process first. This is what forces the "expanding ring" behavior.

```
Queue state during BFS (simplified example, 3x3 grid):

Step 1: [S]              <- start
Step 2: [A, B]           <- neighbors of S (1 step away)
Step 3: [B, C, D]        <- A processed, its neighbors added (still 1 or 2 steps)
Step 4: [C, D, E, F]     <- B processed
...
```

Cells closer to the start always appear earlier in the queue.

### Code: `bfs()` in `greedy-bfs.c`

The key loop:

```c
while (!queue_empty(&q)) {
    cur = queue_pop(&q);           /* oldest cell = closest to start */

    if (cur is goal) { return; }

    for each neighbor {
        queue_push(&q, neighbor);  /* added to back — processed last */
    }
}
```

---

## Part 3 — Greedy BFS: The Fast One

**Greedy Best-First Search** always processes the cell that *looks* closest to the goal, based on a heuristic estimate.

It is "greedy" because at every step it makes the locally optimal choice (go toward the goal) without considering whether that choice leads to a globally optimal path.

### The heuristic: Manhattan distance

```
h(cell) = |cell.row - goal.row| + |cell.col - goal.col|
```

This counts how many steps it would take to reach the goal *if there were no walls*. It is always an optimistic (never over-estimated) guess.

**Why Manhattan and not straight-line distance?**
Because we can only move in 4 directions (up/down/left/right), not diagonally. Manhattan distance exactly matches how many moves it would take in open space.

### The data structure: Priority Queue

Greedy BFS uses a priority queue where the *lowest heuristic score* comes out first. This replaces the queue from BFS.

```
Priority queue state during Greedy BFS (same 3x3 grid):

After pushing S's neighbors:
  [(A, h=3), (B, h=5)]   <- A looks closer to goal

Pop A (h=3 wins), push A's neighbors:
  [(B, h=5), (C, h=2), (D, h=4)]

Pop C (h=2 wins):
  [(B, h=5), (D, h=4), (E, h=1)]

Pop E (h=1 wins) — rushing toward the goal!
```

The algorithm "rushes" toward the goal instead of expanding evenly.

### The ONLY code difference between BFS and Greedy BFS

```c
/* BFS: pop the oldest cell */
cur = queue_pop(&q);

/* Greedy BFS: pop the cell closest to the goal */
cur = pqueue_pop(&pq);

/* BFS: push with no priority */
queue_push(&q, neighbor);

/* Greedy BFS: push with heuristic priority */
h = heuristic(nr, nc, goal);
pqueue_push(&pq, neighbor, h);
```

That is it. Everything else is identical. Read both functions in `greedy-bfs.c` side by side and verify this.

---

## Part 4 — Where They Differ (With Examples)

### Example A: Open space

```
S . . . . . . . . . G
```

Both algorithms find the same path. BFS explores every cell like a ripple. Greedy BFS goes straight right (closer to G at every step). Greedy BFS explores far fewer cells.

**Winner:** Greedy BFS (explores fewer cells, same path).

---

### Example B: Wall requiring a detour

```
S . . . . # . . . . .
. . . . . # . . . . .
. . . . . . . . . . .   <- only opening through the wall
. . . . . # . . . . .
. . . . . # . . . . G
```

BFS expands outward, eventually finds the gap at row 2, and finds the shortest path.

Greedy BFS rushes right (toward G's column), hits the wall, then has to backtrack. It may still find a path, but it might take a longer route because it "wants" to go right and resists going down first.

**Winner:** BFS (guaranteed shortest; Greedy may be longer or explore more cells here).

---

### Example C: The trade-off in game AI

In a real game map (large, mostly open, with scattered walls):
- BFS explores thousands of cells per enemy per frame.
- Greedy BFS explores hundreds, and the path is "good enough."
- For 50 enemies on screen, the difference is frame rate.

**Winner:** Greedy BFS for performance. BFS for correctness.

---

## Part 5 — What the Output Tells You

When you run the program, you will see:

```
  S=start  G=goal  #=wall  *=path  ~=explored  .=untouched
```

- Count the `~` cells in the BFS result — that is how much work BFS did.
- Count the `~` cells in the Greedy BFS result — that is how much less work Greedy did.
- Count the `*` cells — that is the path length. Are they equal?

The table at the bottom summarizes:

```
  Algorithm      | Explored | Path Steps
  ---------------|----------|------------
  BFS            |       XX |         XX
  Greedy BFS     |       XX |         XX
```

---

## Part 6 — A* is the Next Step

You now know both building blocks of A*:

| Algorithm | Priority formula | Behavior |
|-----------|-----------------|----------|
| BFS | `g(n)` — steps from start | Shortest path, slow |
| Greedy BFS | `h(n)` — estimate to goal | Fast, not always shortest |
| **A\*** | `g(n) + h(n)` — both | **Shortest path AND fast** |

`g(n)` keeps A* honest (it cannot ignore the actual cost of a long path).
`h(n)` keeps A* fast (it rushes toward the goal instead of exploring blindly).

When `h(n)` is always `0`, A* becomes BFS.
When `g(n)` is always `0`, A* becomes Greedy BFS.

---

## Part 7 — Godot Connection

Godot provides several navigation tools. Here is how they map to what you just learned:

| Godot Tool | Underlying Algorithm | When to Use |
|------------|---------------------|-------------|
| `AStarGrid2D` | A* on a uniform grid | Tile-based games (your starting point) |
| `AStar2D` / `AStar3D` | A* on a custom graph | When tiles are uneven (terrain costs) |
| `NavigationServer2D/3D` | A* with mesh navigation | Complex 3D worlds, physics-based movement |

**AStarGrid2D example (GDScript):**

```gdscript
var astar = AStarGrid2D.new()
astar.region = Rect2i(0, 0, 10, 10)  # 10x10 grid
astar.cell_size = Vector2(64, 64)
astar.update()

# Mark walls
astar.set_point_solid(Vector2i(3, 2), true)

# Find path from (0,0) to (9,9)
var path = astar.get_point_path(Vector2i(0, 0), Vector2i(9, 9))
```

The path you get back is what `*` marks in your C program — the sequence of cells to walk through.

**Why learn C first?**
Godot hides the algorithm. When something goes wrong — an enemy walks through a wall, avoids a valid path, or tanks your frame rate — you need to know what is happening inside. The C code you just read *is* what Godot runs, written at a lower level. You now have that mental model.

---

## Exercises

Work through these in order. Each one builds on the last.

### Exercise 1 — Trace by hand

Pick the 5x5 grid below. Trace BFS step by step on paper.
Write down the queue contents after each cell is processed.

```
S . . . .
. # # # .
. # . # .
. # # # .
. . . . G
```

Then trace Greedy BFS. Does it find the same path? Does it explore fewer cells?

---

### Exercise 2 — Modify the map

In `greedy-bfs.c`, change the `MAP` array to create a map where:
a) Both algorithms find the same path length.
b) BFS finds a shorter path than Greedy BFS.

Run the program to verify. Explain in a comment why your map causes case (b).

---

### Exercise 3 — Count without running

Look at this grid (4 rows, 6 cols, S at top-left, G at bottom-right):

```
S . . . . .
. # # # # .
. # . . # .
. . . . . G
```

Without running any code:
1. What is the Manhattan distance from S to G?
2. What is the shortest path length (number of steps)?
3. Are they equal? Why or why not?

---

### Exercise 4 — Diagonal movement

The current code uses 4 directions (up, down, left, right).
Modify the `DR` and `DC` arrays to add diagonal movement (8 directions total).

What heuristic should you use instead of Manhattan distance for diagonal movement?
(Hint: look up "Chebyshev distance".)

---

### Exercise 5 — Weighted cells

In the current code, all open cells cost the same to enter.
Real games have terrain: grass (fast), mud (slow), water (very slow).

How would you modify Greedy BFS to account for terrain cost?
What happens to the "guaranteed shortest path" property of BFS when cells have different costs?
(Hint: think about Dijkstra's algorithm — the weighted version of BFS.)

---

### Exercise 6 — Implement A*

Combine BFS and Greedy BFS into a single A* function.

The priority of each cell should be `g(n) + h(n)`, where:
- `g(n)` = number of steps from the start to `n` (track this in a separate array)
- `h(n)` = `heuristic(n.r, n.c, goal)`

Add the A* result to the comparison table in `main()`. Does it always find the shortest path? Does it always explore fewer cells than BFS?

---

## Key Terms Reference

| Term | Definition |
|------|-----------|
| **Pathfinding** | Finding a valid route between two points on a map |
| **BFS** | Breadth-First Search; explores by distance from start; guarantees shortest path |
| **Greedy BFS** | Always explores the cell that looks closest to the goal; fast but not guaranteed shortest |
| **Heuristic** | An estimate; here, Manhattan distance from a cell to the goal |
| **Manhattan distance** | `\|Δrow\| + \|Δcol\|`; steps needed with no walls and no diagonals |
| **Queue (FIFO)** | First in, first out; the container BFS uses |
| **Priority Queue** | Entries have scores; the lowest score exits first; Greedy BFS uses this |
| **came_from[]** | Array storing where each cell was reached from; used to reconstruct the path |
| **A\*** | Combines BFS's `g(n)` cost and Greedy's `h(n)` estimate; best of both |
| **AStarGrid2D** | Godot's built-in A* implementation for uniform tile grids |
