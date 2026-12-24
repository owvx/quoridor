# Quoridor with Classical AI

A two-player Quoridor game in C++17, with a Qt desktop interface and several
classical AI opponents. The project also includes command-line tournaments and
search benchmarks.

[Read the project report](./Quoridor_Report.pdf) ·
[Open the generated analysis report](./quoridor_analysis.html)

## Features

- Human vs Human and Human vs Bot play on a 9×9 board.
- Random, Greedy, Minimax, and Alpha-Beta opponents.
- Legal pawn jumps and side steps, plus walls that preserve a route to each goal.
- Undo, redo, and save/load (`.qsave`) in the GUI.
- Automated bot matchups, search benchmarks, and an HTML results report.

## Project layout

```text
include/quoridor/       Public game, evaluation, and bot interfaces
src/
  QuoridorHelpers.cpp   Board state, legal moves, BFS paths, apply/undo
  Evaluation.cpp        Position scoring
  RandomBot.cpp         Random legal move
  GreedyBot.cpp         Best one-ply evaluation
  MinimaxBot.cpp        Fixed-depth search with a transposition cache
  AlphaBetaBot.cpp      Iterative-deepening alpha-beta search
  SearchCache.h         Shared transposition-table key generation
  main.cpp              Tournament runner and HTML analysis report
  bonus_benchmark.cpp   Search-configuration node-count benchmark
  gui/                  Qt board widget and game controls
CMakeLists.txt          Library, GUI, CLI, and benchmark targets
quoridor_analysis.html  Example analysis report
Quoridor_Report.pdf     Design, experiments, and project results
```

### What happens on a turn

The board is represented as a 17×17 character grid: even/even coordinates are
pawn squares; the positions between them hold wall segments and anchors. A wall
is placed only if its three positions are empty and breadth-first search (BFS)
still finds a route to the goal for both players.

```mermaid
flowchart TD
    Start["Player turn"] --> Choice{"Choose an action"}
    Choice --> Pawn["Move pawn"]
    Choice --> Wall["Place wall"]
    Pawn --> Rules["Check movement, jumps,<br/>and side steps"]
    Wall --> Empty["Check wall positions are empty"]
    Empty --> Paths["BFS checks both paths remain open"]
    Rules --> Apply["Apply legal move"]
    Paths --> Apply
    Apply --> Win{"Reached goal?"}
    Win -->|Yes| End["Game over"]
    Win -->|No| Next["Switch player"]
```

## AI opponents

| GUI level | Strategy |
| --- | --- |
| Easy — Random | Chooses uniformly from legal moves. |
| Easy 2 — Greedy | Chooses the best immediate position score; does not search the opponent's reply. |
| Medium — Minimax | Searches 3 plies and reuses cached positions. |
| Hard — Alpha-Beta | Iterative deepening with alpha-beta pruning, move ordering, a transposition table, and a 2-second move budget. It returns the best move from the last completed depth. |

The evaluation function scores a position from one player's perspective:

```text
100 × (opponent shortest-path distance − own shortest-path distance)
+ 10 × (own walls remaining − opponent walls remaining)
```

Wins and losses receive much larger scores than ordinary positions.

## Build and play

Install CMake 3.16 or later and a C++17 compiler. Qt 6 with the Widgets and
Concurrent modules is needed for the GUI; it is optional for building the CLI
and benchmarks. Use a Qt kit built for the same compiler as your CMake
generator.

### Windows (Visual Studio generator)

Set `CMAKE_PREFIX_PATH` to your Qt kit, then build the executables:

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:\Qt\6.x\msvc2022_64"
cmake --build build --config Release --target quoridor_gui quoridor_cli quoridor_bonus_benchmark
```

Start the GUI:

```powershell
.\build\Release\quoridor_gui.exe
```

If you do not have Qt installed, omit `quoridor_gui` from the build command.
The GUI target is only generated when CMake finds Qt 6.

### Linux or macOS

Install a C++17 compiler, CMake, and (for the GUI) Qt 6 Widgets and Concurrent.
Configure with your Qt installation prefix if CMake does not find it
automatically:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="/path/to/Qt/6"
cmake --build build --target quoridor_gui quoridor_cli quoridor_bonus_benchmark
./build/quoridor_gui
```

The GUI lets you select Human vs Human or Human vs Bot, choose the bot and
starting side, place walls, and undo/redo or save/load a game.

## Run the experiments

Run the CLI from the build output directory so its generated
`quoridor_analysis.html` does not overwrite the example report in the project
root. The full run plays five 50-game matchups (250 games total), then runs the
fixed-depth search benchmarks. Alpha-Beta uses a 2-second budget per move, so a
full run may take a while.

**Windows:**

```powershell
Push-Location .\build\Release
.\quoridor_cli.exe
Start-Process .\quoridor_analysis.html
Pop-Location
```

**Linux or macOS:**

```sh
cd build
./quoridor_cli
```

The HTML report is written to the current working directory. It includes
pairwise win rates, search workload, pruning savings, and the bonus comparison
of move ordering and transposition tables. The output is regenerated on each
full run; randomized tie-breaking and time-limited search mean match results
can vary.

### Focused runs

From the repository root on Windows:

```powershell
.\build\Release\quoridor_cli.exe --depth-probe
.\build\Release\quoridor_cli.exe --minimax-vs-hard
.\build\Release\quoridor_bonus_benchmark.exe 3 0 20
```

On Linux or macOS, use `./build/quoridor_cli` and
`./build/quoridor_bonus_benchmark` in place of the Windows executable paths.

- `--depth-probe` measures completed Alpha-Beta depth and nodes across 20
  positions.
- `--minimax-vs-hard` runs a 50-game Minimax vs Alpha-Beta matchup and prints
  wins and search-node totals.
- `quoridor_bonus_benchmark [depth] [first-position] [end-position]` compares
  plain alpha-beta, move ordering, a transposition table, and both together.
  The position range is half-open (`first-position` included, `end-position`
  excluded); defaults are `3 0 20`.

## Results from the project report

The charts below reproduce the report's experiment results. They are a
reference snapshot, not guaranteed output from a future run.

### Match wins (50 games per pairing)

Each bar shows wins by the first-named bot; the table gives both sides' results.

```mermaid
xychart-beta
    title "First-named bot wins"
    x-axis ["Medium/Easy", "Hard/Easy", "Medium/Hard", "Hard/Greedy", "Medium/Greedy"]
    y-axis "Wins out of 50" 0 --> 50
    bar [50, 50, 16, 49, 49]
```

| Matchup (first vs second) | First wins | Second wins | Draws |
| --- | ---: | ---: | ---: |
| Medium vs Easy | 50 (100%) | 0 | 0 |
| Hard vs Easy | 50 (100%) | 0 | 0 |
| Medium vs Hard | 16 (32%) | 34 (68%) | 0 |
| Hard vs Greedy | 49 (98%) | 1 (2%) | 0 |
| Medium vs Greedy | 49 (98%) | 1 (2%) | 0 |

### Alpha-Beta pruning

The report compared unpruned and Alpha-Beta searches at depth 2 on the same
20 positions. Alpha-Beta visited about 96.9% fewer nodes on average.

```mermaid
xychart-beta
    title "Average nodes per position at depth 2"
    x-axis ["Without pruning", "Alpha-Beta"]
    y-axis "Nodes" 0 --> 11000
    bar [10617.5, 333.1]
```

### Search improvements

Average node counts from the report's fixed-depth comparison:

| Alpha-Beta variant | Depth 3 | Depth 4 | Nodes saved at depth 4 |
| --- | ---: | ---: | ---: |
| Plain | 16,600 | 80,672 | — |
| Move ordering | 11,648 | 46,241 | 42.7% |
| Transposition table | 16,585 | 70,294 | 12.9% |
| Move ordering + table | 11,581 | 40,148 | 50.2% |

Move ordering and the transposition table returned the same root scores as
plain alpha-beta for all 20 positions in that experiment. Node reductions are
not necessarily equivalent to wall-clock speedups.

### Hard-bot search depth

Average completed depth varied with the opponent and game length. These are
averages from the report, not fixed depth limits.

```mermaid
xychart-beta
    title "Hard bot average completed depth"
    x-axis ["vs Random", "vs Greedy", "vs Medium"]
    y-axis "Plies searched" 0 --> 11
    bar [4.51, 4.17, 10.23]
```
