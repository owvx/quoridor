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
int dx[] = {0, 2, 0, -2};
int dy[] = {-2, 0, 2, 0};
bool isValidCell(int row, int col) {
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
PlayerPosition A={0, 8};
PlayerPosition B={16, 8};
struct GameState {
    string board;            // Exactly 17 * 17 characters
    int wallsLeftA = 10;
    int wallsLeftB = 10;
    char currentPlayer = PLAYER_A;
};

int indexOf(int row, int col);
char opponentOf(char player);

// Is this board state legal? (size, pawns, wall counts, both players have a path)
bool isValidState(const GameState& state);

// Every legal move for the current player and its heuristic value.
vector<pair<Move, int>> generateLegalMoves(const GameState& state);
/*

*/
bool hasPathToGoal(const GameState& state, char player);

// Large sentinel (e.g. 100000) if no path exists.
int shortestPathDistance(const GameState& state, char player);

bool isGameOver(const GameState& state, char& winner);

void applyMove(GameState& state, const Move& move);
void undoMove(GameState& state, const Move& move);