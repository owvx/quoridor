# Quoridor

A Quoridor game project aiming to support four-player games and bots at
different difficulty levels.

## Status

The project is under development. The game rules, evaluation, and bot files are
currently scaffolding with TODO implementations, so the game is not playable
yet.

## Project layout

| Files | Purpose |
| --- | --- |
| `include/quoridor/QuoridorHelpers.h`, `src/QuoridorHelpers.cpp` | Board state, move types, and game-rule helpers |
| `include/quoridor/Bot.h` | Shared interface for bot implementations |
| `include/quoridor/RandomBot.h`, `src/RandomBot.cpp`; `include/quoridor/GreedyBot.h`, `src/GreedyBot.cpp` | Simple bot implementations |
| `include/quoridor/MinimaxBot.h`, `src/MinimaxBot.cpp`; `include/quoridor/AlphaBetaBot.h`, `src/AlphaBetaBot.cpp` | Search-based bot implementations |
| `include/quoridor/Evaluation.h`, `src/Evaluation.cpp` | Position scoring shared by search-based bots |

## Building

The project builds as a C++17 library; it does not yet include an executable or
test target.

```sh
cmake -S . -B build
cmake --build build
```
