# Quoridor

A two-player Quoridor game with a bot-analysis CLI and a Qt Widgets interface.

## Status

The GUI supports two-player games. The CLI runs bot matchups and search
analysis; some bot implementations and four-player support remain in
development.
Greedy and Alpha-Beta randomly break ties between equally ranked moves.

## Project layout

| Files | Purpose |
| --- | --- |
| `include/quoridor/QuoridorHelpers.h`, `src/QuoridorHelpers.cpp` | Board state, move types, and game-rule helpers |
| `src/main.cpp` | Bot matchup and search-analysis command-line runner |
| `src/gui/` | Qt Widgets graphical interface |
| `include/quoridor/Bot.h` | Shared interface for bot implementations |
| `include/quoridor/RandomBot.h`, `src/RandomBot.cpp`; `include/quoridor/GreedyBot.h`, `src/GreedyBot.cpp` | Simple bot implementations |
| `include/quoridor/MinimaxBot.h`, `src/MinimaxBot.cpp`; `include/quoridor/AlphaBetaBot.h`, `src/AlphaBetaBot.cpp` | Search-based bot implementations |
| `include/quoridor/Evaluation.h`, `src/Evaluation.cpp` | Position scoring shared by search-based bots |

## Building

The project builds as a C++17 library and CLI, plus helper tests when their
source is present. The Qt GUI target is added when Qt 6 Widgets is available to
CMake.

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="<Qt 6 installation prefix>"
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Build `quoridor_gui` to run the graphical interface, or `quoridor_cli` for the
command-line version. On Windows with the Visual Studio generator, the
executables are in `build\Debug\`. When available, `windeployqt` copies the
Qt runtime files beside the GUI executable.

Run `quoridor_cli` to run bot matchups and generate `quoridor_analysis.html`.
Run `quoridor_cli --depth-probe` to measure completed search depth on 20
deterministic positions without running the full matchup analysis.
