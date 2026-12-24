#pragma once

#include <string>
#include <utility>
#include <vector>

using namespace std;

constexpr int BOARD_SIZE = 17;
// 9x9 cells, 8x8 gaps between them



constexpr int CELL_COUNT = 9;

constexpr char EMPTY_CELL = '.';
constexpr char EMPTY_GAP  = '*';
constexpr char WALL       = '#';
constexpr char PLAYER_A   = 'A';
 constexpr char PLAYER_B   = 'B';
 constexpr int dx[] = {0, 2, 0, -2};
 constexpr int dy[] = {-2, 0, 2, 0};
inline bool isValidCell(int row, int col) {
    return row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE;
}

enum class MoveType { Pawn, HorizontalWall, VerticalWall };

struct Move {
    MoveType type{};
    int row = -1;       // Expanded-board coordinates (0..16). Pawn: start square
    int col = -1;
    int toRow = -1;     // Pawn moves only
    int toCol = -1;
};
struct PlayerPosition {
    int row;
    int col;
}; 
constexpr PlayerPosition A={0, 8};
constexpr PlayerPosition B={16, 8};
struct GameState {
    string board;            // Exactly 17 * 17 characters
    PlayerPosition playerAPosition = A;
    PlayerPosition playerBPosition = B;
    int wallsLeftA = 10;
    int wallsLeftB = 10;
    char currentPlayer = PLAYER_A;
};

GameState makeInitialState();

// Is this board state legal? (size, pawns, wall counts, both players have a path)
bool isValidState(const GameState& state);

// pair: <Move, heuristic value for this move>
vector<pair<Move, int>> generateLegalMoves(const GameState& state);
// Legal moves without computing per-move heuristic scores.
vector<Move> generateLegalMovesUnscored(const GameState& state);

bool hasPathToGoal(const GameState& state, char player);

// Large sentinel (e.g. 100000) if no path exists.
int shortestPathDistance(const GameState& state, char player);

bool isGameOver(const GameState& state, char& winner);

void applyMove(GameState& state, const Move& move);
void undoMove(GameState& state, const Move& move);