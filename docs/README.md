# csoup documentation

| Document | What's in it |
|----------|--------------|
| [`architecture.md`](architecture.md) | Module layout, the dependency graph, coordinate conventions, and the invariants that make the two tools agree. **Read this before changing anything structural.** |
| [`api.md`](api.md) | The public surface of every module, for calling csoup from code rather than through the menu. |
| [`map-format.md`](map-format.md) | The text and JSON map formats, the tile palette, and the loaders' precedence rules. |
| [`imported/`](imported/) | Prose kept from the two projects folded into csoup — the BFS/greedy-BFS lesson, `astar.pseudo`, and the a-star README. |

Elsewhere in the repo:

| File | What's in it |
|------|--------------|
| [`../README.md`](../README.md) | What csoup is, how to run it, the menu reference, and the **design notes** — the decisions and their reasoning. |
| [`../BUILD.md`](../BUILD.md) | Full build instructions, the sanitizer build, and troubleshooting. |
| [`../TODO.md`](../TODO.md) | The roadmap, ordered by what unblocks what. Includes a **Rejected** section and deferred items with explicit adoption criteria. |
| [`../CHANGELOG.md`](../CHANGELOG.md) | What changed and why. |

## Where to start

**Using the tools:** `../README.md`, then `map-format.md` if you want to
hand-write a level.

**Calling csoup from code:** `api.md`, with `architecture.md` alongside it for
the invariants — particularly the rule that everything asking "can something
stand here?" must call `isPassable()`.

**Changing csoup:** `architecture.md` first, then the design notes in
`../README.md`. `TODO.md` records what was considered and rejected, so a change
that looks obviously missing may have been deliberately declined with reasoning
attached.
