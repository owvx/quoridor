# Quoridor

A two-player Quoridor game written in C++17 with a Qt 6 Widgets GUI.

## Project specifications

- The board is 9 × 9 squares. Players start on opposite sides and race to reach
  the far edge.
- Each player starts with 10 walls. Walls block movement, cannot overlap, and
  cannot completely block either player's route.
- Players can move to adjacent squares or jump an adjacent pawn when the rules
  allow it.
- The GUI supports Human vs Human and Human vs Bot games. Available bots are
  Random, Greedy, Minimax, and Alpha-Beta.
- Games can be saved and loaded. Undo and redo are available during play; in
  Human vs Bot mode they operate on a full human turn.
- The project also includes a command-line bot matchup and search-analysis
  runner.

## Run the GUI

Install CMake, a C++17 compiler, and Qt 6 with the Widgets and Concurrent
modules. The Qt kit must match the compiler used by CMake.

On Windows with the Visual Studio generator, replace the example Qt path with
the installed Qt kit directory:

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:\Qt\6.x\msvc2022_64"
cmake --build build --config Release --target quoridor_gui
.\build\Release\quoridor_gui.exe
```

For a single-configuration generator, configure and run the GUI with:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="/path/to/Qt/6"
cmake --build build --target quoridor_gui
./build/quoridor_gui
```

If CMake cannot find Qt 6 Widgets and Concurrent, it does not create the GUI
target. On Windows, CMake runs `windeployqt` after a successful GUI build when
that tool is available. If it is not, add the Qt kit's `bin` directory to
`PATH` before launching the GUI.

In the GUI, choose a game mode and (for Human vs Bot) a bot and starting side.
Select a highlighted square to move or choose a wall orientation and select a
highlighted wall position. Use **Undo** and **Redo** to navigate moves, and
**Save** and **Load** to work with `.qsave` game files.
