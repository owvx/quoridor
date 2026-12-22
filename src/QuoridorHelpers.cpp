#include "quoridor/QuoridorHelpers.h"

int indexOf(int row, int col) {
    // TODO
    return -1;
}

char opponentOf(char player) {
    // TODO
    return '\0';
}

bool isValidState(const GameState& state) {
    // TODO:
    // 1. Board is BOARD_SIZE * BOARD_SIZE, characters match their positions.
    // 2. Exactly one A and one B, on cell centres.
    // 3. Wall counters and currentPlayer are valid.
    // 4. hasPathToGoal() is true for both players.
    return false;
}

std::vector<Move> generateLegalMoves(const GameState& state) {
    // TODO:
    // 1. Build only legal pawn moves (including jumps / diagonal jumps).
    // 2. Build walls only where all three positions are free and walls remain.
    // 3. For walls, apply to a copy and keep those passing isValidState().
    return {};
}

bool hasPathToGoal(const GameState& state, char player) {
    // TODO: BFS over the 9x9 cells.
    return false;
}

int shortestPathDistance(const GameState& state, char player) {
    // TODO: BFS
    return 0;
}

bool isGameOver(const GameState& state, char& winner) {
    // TODO
    return false;
}

void applyMove(GameState& state, const Move& move) {
    // TODO: update board, wall counter, currentPlayer.
}

void undoMove(GameState& state, const Move& move) {
    // TODO: reverse applyMove.
}