# Quoridor

A Quoridor game project aiming to support four-player games and bots at
different difficulty levels.

## Status

The project is under development. The game-rule helpers implement the current
two-player A/B model; evaluation and bot files still contain TODO
implementations. There is no executable or four-player support yet.

## Project layout

| Files | Purpose |
| --- | --- |
| `include/quoridor/QuoridorHelpers.h`, `src/QuoridorHelpers.cpp` | Board state, move types, and game-rule helpers |
| `include/quoridor/Bot.h` | Shared interface for bot implementations |
| `include/quoridor/RandomBot.h`, `src/RandomBot.cpp`; `include/quoridor/GreedyBot.h`, `src/GreedyBot.cpp` | Simple bot implementations |
| `include/quoridor/MinimaxBot.h`, `src/MinimaxBot.cpp`; `include/quoridor/AlphaBetaBot.h`, `src/AlphaBetaBot.cpp` | Search-based bot implementations |
| `include/quoridor/Evaluation.h`, `src/Evaluation.cpp` | Position scoring shared by search-based bots |

## Building

The project builds as a C++17 library and includes a helper test target, but no
executable.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build -C Debug --output-on-failure
```
