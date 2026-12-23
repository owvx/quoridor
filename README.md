# Quoridor

A two-player Quoridor game with command-line and Qt Widgets interfaces.

## Status

The CLI and GUI support two human players. The GUI also offers random, greedy,
minimax (depth 4), and alpha-beta bots. Four-player support is still under
development.

## Project layout

| Files | Purpose |
| --- | --- |
| `include/quoridor/QuoridorHelpers.h`, `src/QuoridorHelpers.cpp` | Board state, move types, and game-rule helpers |
| `src/main.cpp` | Two-player command-line game |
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

Use `--config Release` (or `-DCMAKE_BUILD_TYPE=Release` with single-config
generators) to play against the minimax bot; it is several times slower in Debug.

Build `quoridor_gui` to run the graphical interface, or `quoridor_cli` for the
command-line version. On Windows with the Visual Studio generator, the
executables are in `build\Debug\`. When available, `windeployqt` copies the
Qt runtime files beside the GUI executable.

The CLI accepts `u`, `d`, `l`, or `r` to move the pawn. For a blocked jump with
two sidesteps, choose `l` or `r` when prompted. Use `h row col` or `v row col`
to place a wall at anchor coordinates 0-7. Enter `help` for command syntax.
